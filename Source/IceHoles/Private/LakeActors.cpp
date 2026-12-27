#include "LakeActors.h"
#include "LakeHUD.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Widgets/SWeakWidget.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Sound/SoundBase.h"
#include "Engine/Texture2D.h"

ALakeWalker::ALakeWalker()
{
    GetCharacterMovement()->MaxWalkSpeed=400;
    bUseControllerRotationYaw=true;
    BaseEyeHeight=68;
}

void AFishingSpotBase::BeginRoute(AExpeditionDirector& D) const { D.Model().Walk(SpotId); }
void AFishingRodBase::SetLine(AExpeditionDirector& D, bool Held) { D.Model().Hook(Held); }
void AFishingRodBase::Fold(AExpeditionDirector& D) { D.Model().Fold(); }
void ACampfire::AddLog(AExpeditionDirector& D) { D.Model().Feed(); }

void UWarmthComponent::Observe(const lake::Expedition& M)
{
    const int32 Next = lake::WarmthBand(M.heat, M.data.rules);
    if (Band != Next)
    {
        Band = Next;
        OnBandChanged.Broadcast(Band);
    }
}

ALakeGameMode::ALakeGameMode()
{
    DefaultPawnClass = ALakeWalker::StaticClass();
    PlayerControllerClass = ALakeController::StaticClass();
    GameStateClass = AExpeditionDirector::StaticClass();
}

AExpeditionDirector::AExpeditionDirector()
{
    PrimaryActorTick.bCanEverTick = true;
    Warmth = CreateDefaultSubobject<UWarmthComponent>(TEXT("Warmth"));
}

void AExpeditionDirector::BeginPlay()
{
    Super::BeginPlay();
    FString Preset = TEXT("Lake"), Rules, Profiles;
    GConfig->GetString(TEXT("Lake"), TEXT("Profile"), Preset, GGameIni);
    const FString Data = FPaths::ProjectContentDir() / TEXT("Data");
    lake::Profile P{};
    if (!FFileHelper::LoadFileToString(Rules, *(Data / TEXT("Expedition.csv"))) ||
        !FFileHelper::LoadFileToString(Profiles, *(Data / TEXT("Spots.csv"))) ||
        !lake::ReadProfile(TCHAR_TO_UTF8(*Rules), TCHAR_TO_UTF8(*Profiles), TCHAR_TO_UTF8(*Preset), P))
    {
        LoadIssue = TEXT("Проверьте профиль Lake или Bench и таблицы Content/Data.");
        return;
    }
    for (const auto& Spot : P.spots)
    {
        auto* Actor = GetWorld()->SpawnActor<AFishingSpotBase>(
            Spot.surgeForce ? ASurgeSpot::StaticClass() : ACalmSpot::StaticClass());
        if (!Actor) { LoadIssue = TEXT("Ошибка создания лунки"); return; }
        Actor->SpotId = Spot.id;
        Spots.Add(Actor);
    }
    Rod = GetWorld()->SpawnActor<AStarterRod>();
    Camp = GetWorld()->SpawnActor<ACampfire>();
    if (!Rod || !Camp) { LoadIssue = TEXT("Ошибка создания снасти или костра"); return; }
    Session = MakeUnique<lake::Expedition>(P);
    ReadJournal();
    TArray<AActor*> Tagged;
    UGameplayStatics::GetAllActorsWithTag(this,TEXT("LakeFlame"),Tagged);
    for(auto* A:Tagged) Flames.Add(A);
    StartedAt = GetWorld()->GetTimeSeconds();
    Warmth->Observe(*Session);
}

void AExpeditionDirector::SyncClock()
{
    if (!Session || Screen!=1 || !Session->Active()) return;
    const double Elapsed = (GetWorld()->GetTimeSeconds() - StartedAt) * 1000.0;
    const int32 Stamp = FMath::FloorToInt(FMath::Min(Elapsed, double(Session->data.rules.dayMs)));
    SenseShore();
    const auto PreviousCue=Session->cue;
    const int PreviousReelMs=Session->rod.hookedMs;
    const int OldBand=Warmth->Band;
    Session->Advance(Stamp - Session->now);
    Warmth->Observe(*Session);
    const TCHAR* Sound=nullptr;
    if(PreviousCue!=Session->cue){
        switch(Session->cue){
            case lake::Cue::DoubleNod: Sound=TEXT("NodDouble");break;
            case lake::Cue::FalseNibble: Sound=TEXT("LineBrush");break;
            case lake::Cue::Catch: Sound=TEXT("IceSplash");CatchAt=Session->now;Mark=0;break;
            case lake::Cue::Surge: Sound=TEXT("LineWhine");break;
            default: break;
        }
    }
    // Rustling cloth can coincide with a double nod. Preserve both cues.
    if(OldBand<Warmth->Band)
        UGameplayStatics::PlaySound2D(this,LoadObject<USoundBase>(nullptr,TEXT("/Game/Lake/Art/SFX_MittenRustle.SFX_MittenRustle")));
    if(Session->phase==lake::Phase::Hooked && Session->anchor>0){
        const auto& P=Session->data.spots[Session->anchor-1];
        for(const int At:{P.surge1,P.surge2})
            if(PreviousReelMs<At && Session->rod.hookedMs>=At) { Sound=TEXT("LineWhine"); SurgeAtMs=Session->now; }
    }
    if(Sound) UGameplayStatics::PlaySound2D(this,LoadObject<USoundBase>(nullptr,*FString::Printf(TEXT("/Game/Lake/Art/SFX_%s.SFX_%s"),Sound,Sound)));
    if(FlameVisible!=(Session->fire>0)){
        FlameVisible=Session->fire>0;
        for(auto& A:Flames) if(A) A->SetActorHiddenInGame(!FlameVisible);
    }
}

void AExpeditionDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    SyncClock();
}

void AExpeditionDirector::Command(uint8 Action)
{
    if (!Session) return;
    SyncClock();
    if(Action==10 && Screen!=0 && Session->Active()){
        Screen=Screen==1?2:1;
        if(Screen==2) Session->Hook(false);
        StartedAt=GetWorld()->GetTimeSeconds()-Session->now*.001;
        return;
    }
    if(Action==11 && Screen==0){Restore();return;}
    if(Action==12 && Screen==2){
        if(StoreShore()) UKismetSystemLibrary::QuitGame(this,UGameplayStatics::GetPlayerController(this,0),EQuitPreference::Quit,false);
        return;
    }
    if(Action==13 && Screen!=1){UKismetSystemLibrary::QuitGame(this,UGameplayStatics::GetPlayerController(this,0),EQuitPreference::Quit,false);return;}
    if((Screen==0 && Action==4) || (Screen==1 && !Session->Active() && Action==9)){
        const auto P=Session->data;
        Restore(); // Keep generation monotonic when starting another expedition.
        Session=MakeUnique<lake::Expedition>(P);
        Mark=1;FedAt=SurgeAtMs=-2000;Warmth->Observe(*Session);
        Screen=1;Message.Empty();StartedAt=GetWorld()->GetTimeSeconds();PlaceAt(0);return;
    }
    if(Screen!=1 || !Session->Active())return;
    if (Action >= 1 && Action <= 3) { Mark=Action; return; }
    switch (Action)
    {
        case 0: Mark=0; break;
        case 4: Session->Interact(); if(Session->phase==lake::Phase::Won) WriteJournal(); break;
        case 5: {
            auto Before=Session->phase;Rod->SetLine(*this,true);
            if(Before!=Session->phase && Session->phase==lake::Phase::Hooked)
                UGameplayStatics::PlaySound2D(this,LoadObject<USoundBase>(nullptr,TEXT("/Game/Lake/Art/SFX_ReelLatch.SFX_ReelLatch")));
            break;
        }
        case 6: Rod->SetLine(*this, false); break;
        case 7: Rod->Fold(*this); break;
        case 8: {
            auto Before=Session->wood;Camp->AddLog(*this);
            if(Before>Session->wood){
                FedAt=Session->now;
                UGameplayStatics::PlaySound2D(this,LoadObject<USoundBase>(nullptr,TEXT("/Game/Lake/Art/SFX_Ember.SFX_Ember")));
            }
            break;
        }
    }
}

void ALakeController::Act(uint8 Action)
{
    if (auto* D = GetWorld()->GetGameState<AExpeditionDirector>()) D->Command(Action);
}

void ALakeController::SetupInputComponent()
{
    Super::SetupInputComponent();
    auto* Input = Cast<UEnhancedInputComponent>(InputComponent);
    if (!Input || Mapping) return;
    Mapping = NewObject<UInputMappingContext>(this, TEXT("IMC_Lake"));
    struct FBinding { FName Name; FKey Key; uint8 Code; };
    const FBinding Keys[] = {
        {TEXT("IA_Return"),EKeys::Zero,0},{TEXT("IA_Reeds"),EKeys::One,1},
        {TEXT("IA_Island"),EKeys::Two,2},{TEXT("IA_Drop"),EKeys::Three,3},
        {TEXT("IA_Interact"),EKeys::E,4},{TEXT("IA_Hook"),EKeys::LeftMouseButton,5},
        {TEXT("IA_Fold"),EKeys::RightMouseButton,7},{TEXT("IA_Feed"),EKeys::F,8},
        {TEXT("IA_Retry"),EKeys::R,9},{TEXT("IA_Pause"),EKeys::Escape,10},
        {TEXT("IA_Continue"),EKeys::L,11},{TEXT("IA_Save"),EKeys::F5,12},
        {TEXT("IA_Quit"),EKeys::Q,13}};
    for (const FBinding& Key : Keys)
    {
        auto* Action = NewObject<UInputAction>(this,Key.Name);
        Actions.Add(Action);
        Mapping->MapKey(Action,Key.Key);
        Input->BindAction(Action,ETriggerEvent::Started,this,&ALakeController::Act,Key.Code);
        if (Key.Code == 5)
        {
            Input->BindAction(Action,ETriggerEvent::Completed,this,&ALakeController::Act,uint8(6));
            Input->BindAction(Action,ETriggerEvent::Canceled,this,&ALakeController::Act,uint8(6));
        }
    }
    if (auto* Local = GetLocalPlayer())
        if (auto* Subsystem = Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
            Subsystem->AddMappingContext(Mapping,0);
}

void ALakeController::BeginPlay()
{
    Super::BeginPlay();
    if (IsLocalController() && GetWorld()->GetGameViewport())
    {
        SetInputMode(FInputModeGameOnly());
        for(int32 I=0;I<4;++I)
            RodImages.Add(LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Lake/Art/Rod%d.Rod%d"),I,I)));
        for(int32 I=1;I<=3;++I)
            FishImages.Add(LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Lake/Art/Fish%d.Fish%d"),I,I)));
        for(const TCHAR* LayerName:{TEXT("HUDPlate"),TEXT("HUDFlame"),TEXT("HUDHook"),TEXT("HUDCold")})
            HudImages.Add(LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Lake/Art/%s.%s"),LayerName,LayerName)));
        Overlay = SNew(SLakeHUD).Player(this);
        GetWorld()->GetGameViewport()->AddViewportWidgetContent(Overlay.ToSharedRef());
    }
}

void ALakeController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Overlay && GetWorld()->GetGameViewport())
        GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    if (auto* Local = GetLocalPlayer())
        if (auto* S = Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(); S && Mapping)
            S->RemoveMappingContext(Mapping);
    Overlay.Reset();
    Super::EndPlay(Reason);
}
