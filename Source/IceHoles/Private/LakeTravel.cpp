#include "LakeActors.h"
#include "LakeSave.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "Misc/ConfigCacheIni.h"

FVector LakePosition(int32 Id)
{
    static const FVector Points[]={{0,0,0},{2255,821,0},{5262,-1915,0},{9962,872,0}};
    return Points[FMath::Clamp(Id,0,3)];
}
void AExpeditionDirector::SenseShore()
{
    APawn* P=UGameplayStatics::GetPlayerPawn(this,0);
    if (!P || !Session || !Session->Active()) return;
    auto& M=*Session;
    if (M.phase==lake::Phase::Waiting || M.phase==lake::Phase::Bite || M.phase==lake::Phase::Hooked) return;
    int32 Zone=-1;
    for(int32 I=0; I<4; ++I)
        if (FVector::DistSquared2D(P->GetActorLocation(),LakePosition(I)) <= FMath::Square(I==0?220.:190.)) { Zone=I; break; }
    if(Zone==M.anchor) return;
    M.anchor=Zone;
    M.walkLeft=0;
    M.phase=Zone<0?lake::Phase::Walking:Zone==0?lake::Phase::Shore:lake::Phase::Ice;
    M.cue=lake::Cue::Arrived;
}
void ALakeController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);
    if(!IsLocalController() || !GetPawn()) return;
    auto* D=GetWorld()->GetGameState<AExpeditionDirector>();
    if(!D || !D->View() || D->Screen!=1 || !D->View()->Active()) return;
    const auto Phase=D->View()->phase;
    if(Phase==lake::Phase::Waiting || Phase==lake::Phase::Bite || Phase==lake::Phase::Hooked)return;
    const float Forward=int(IsInputKeyDown(EKeys::W))-int(IsInputKeyDown(EKeys::S));
    const float Right=int(IsInputKeyDown(EKeys::D))-int(IsInputKeyDown(EKeys::A));
    FRotator View=GetControlRotation();
    float X=0,Y=0; GetInputMouseDelta(X,Y);
    View.Yaw+=X*.16f; View.Pitch=FMath::Clamp(FRotator::NormalizeAxis(View.Pitch)-Y*.16f,-74.f,65.f);
    SetControlRotation(View);
    const FRotationMatrix Axes(FRotator(0,View.Yaw,0));
    GetPawn()->AddMovementInput(Axes.GetUnitAxis(EAxis::X),Forward);
    GetPawn()->AddMovementInput(Axes.GetUnitAxis(EAxis::Y),Right);
}
void AExpeditionDirector::PlaceAt(int32 At)
{
    auto* P=UGameplayStatics::GetPlayerPawn(this,0);
    if(P) P->SetActorLocation(LakePosition(At)+FVector(-110,-70,110),false,nullptr,ETeleportType::TeleportPhysics);
}
bool AExpeditionDirector::StoreShore()
{
    auto& M=*Session;
    if(M.anchor<0 || !M.Active()) {Message=TEXT("Подойдите к лунке или костру");return false;}
    M.Fold();
    auto* S=Cast<ULakeSave>(UGameplayStatics::CreateSaveGameObject(ULakeSave::StaticClass()));
    S->Generation=Generation+1; S->ContentRevision=M.data.rules.revision;
    S->ElapsedMs=M.now; S->Warmth=M.heat; S->Wood=M.wood; S->FireMs=M.fire;
    S->PlayerAnchor=M.anchor; S->NextBiteSeed=M.nextSeed;
    for(const auto& F:M.bag) S->Caught.Add(F.spotId);
    for(const auto& F:M.delivered) S->Delivered.Add(F.spotId);
    const FString Slot=(S->Generation%2)?TEXT("Advent14_CPP_A"):TEXT("Advent14_CPP_B");
    if(!UGameplayStatics::SaveGameToSlot(S,Slot,0)){Message=TEXT("Ошибка записи на диск");return false;}
    Generation=S->Generation; Message=TEXT("Экспедиция сохранена");return true;
}
bool AExpeditionDirector::Restore()
{
    const auto P=Session->data;
    ULakeSave* Latest=nullptr;
    bool SawInvalid=false;
    for(const TCHAR* Slot:{TEXT("Advent14_CPP_A"),TEXT("Advent14_CPP_B")}){
        if(!UGameplayStatics::DoesSaveGameExist(Slot,0)) continue;
        auto* S=Cast<ULakeSave>(UGameplayStatics::LoadGameFromSlot(Slot,0));
        const bool Valid=S && S->Generation>0 && S->Generation<MAX_int32 && S->DayId==14 &&
            S->SchemaVersion==1 && S->ContentRevision==P.rules.revision && S->ElapsedMs>=0 &&
            S->ElapsedMs<P.rules.dayMs && S->Warmth>0 && S->Warmth<=1000000 &&
            S->Wood>=0 && S->Wood<=P.rules.wood && S->FireMs>=0 && S->FireMs<=P.rules.fireMs+(P.rules.wood-S->Wood)*P.rules.logMs &&
            S->PlayerAnchor>=0 && S->PlayerAnchor<=3 && S->NextBiteSeed>=0 && S->NextBiteSeed<65521 &&
            S->Delivered.IsEmpty() && S->Caught.Num()<=P.rules.dayMs/1000 &&
            !S->Caught.ContainsByPredicate([](int32 V){return V<1 || V>3;});
        if(!Valid){SawInvalid=true;continue;}
        if(!Latest || S->Generation>Latest->Generation) Latest=S;
    }
    if(!Latest){Message=TEXT("Начните новую экспедицию");return false;}
    Session=MakeUnique<lake::Expedition>(P);
    auto& M=*Session;
    Generation=Latest->Generation;M.now=Latest->ElapsedMs;M.heat=Latest->Warmth;
    M.fire=Latest->FireMs;M.wood=Latest->Wood;M.anchor=Latest->PlayerAnchor;M.nextSeed=Latest->NextBiteSeed;
    M.phase=M.anchor?lake::Phase::Ice:lake::Phase::Shore;
    for(int32 Id:Latest->Caught)M.bag.push_back({Id,P.spots[Id-1].grams});
    Mark=M.bag.empty() ? FMath::Max(M.anchor,1) : 0;
    Warmth->Observe(M);FedAt=SurgeAtMs=-2000;
    PlaceAt(M.anchor);Screen=1;StartedAt=GetWorld()->GetTimeSeconds()-M.now*.001;
    Message=SawInvalid?TEXT("Восстановлена целая копия экспедиции"):TEXT("Экспедиция восстановлена");
    return true;
}

void AExpeditionDirector::ReadJournal()
{
    if(auto* J=Cast<ULakeJournal>(UGameplayStatics::LoadGameFromSlot(TEXT("Advent14_CPP_Journal"),0))){
        BestGrams=FMath::Max(0,J->BestGrams);BestCount=FMath::Max(0,J->BestCount);FastMs=FMath::Max(0,J->FastMs);
    }
}
void AExpeditionDirector::WriteJournal()
{
    int32 Grams=0;
    for(const auto& Fish:Session->delivered) Grams+=Fish.grams;
    BestGrams=FMath::Max(BestGrams,Grams);
    BestCount=FMath::Max(BestCount,int32(Session->delivered.size()));
    FastMs=FastMs?FMath::Min(FastMs,Session->now):Session->now;
    auto* J=Cast<ULakeJournal>(UGameplayStatics::CreateSaveGameObject(ULakeJournal::StaticClass()));
    J->BestGrams=BestGrams;J->BestCount=BestCount;J->FastMs=FastMs;
    UGameplayStatics::SaveGameToSlot(J,TEXT("Advent14_CPP_Journal"),0);
}
