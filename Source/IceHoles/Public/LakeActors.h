#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "LakeRules.h"
#include "LakeActors.generated.h"

class SWidget;
class UInputAction;
class UInputMappingContext;
class AExpeditionDirector;
class UTexture2D;
FVector LakePosition(int32 Id);

UCLASS()
class ALakeWalker : public ACharacter
{
    GENERATED_BODY()
public:
    ALakeWalker();
};

UCLASS(Abstract)
class AFishingSpotBase : public AActor
{
    GENERATED_BODY()
public:
    void BeginRoute(AExpeditionDirector& Director) const;
    int32 SpotId = 0;
};
UCLASS()
class ACalmSpot : public AFishingSpotBase { GENERATED_BODY() };
UCLASS()
class ASurgeSpot : public AFishingSpotBase { GENERATED_BODY() };

UCLASS(Abstract)
class AFishingRodBase : public AActor
{
    GENERATED_BODY()
public:
    void SetLine(AExpeditionDirector& Director, bool Held);
    void Fold(AExpeditionDirector& Director);
};
UCLASS()
class AStarterRod : public AFishingRodBase { GENERATED_BODY() };

DECLARE_MULTICAST_DELEGATE_OneParam(FOnWarmthBandChanged, int32);
UCLASS()
class UWarmthComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    void Observe(const lake::Expedition& Model);
    int32 Band = 0;
    FOnWarmthBandChanged OnBandChanged;
};

UCLASS()
class ACampfire : public AActor
{
    GENERATED_BODY()
public:
    void AddLog(AExpeditionDirector& Director);
};

UCLASS()
class AExpeditionDirector : public AGameStateBase
{
    GENERATED_BODY()
public:
    AExpeditionDirector();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void SyncClock();
    void Command(uint8 Action);
    const lake::Expedition* View() const { return Session.Get(); }
    lake::Expedition& Model() { return *Session; }
    FString LoadIssue;
    int32 Screen=0, Mark=1, Generation=0;
    int32 BestGrams=0, BestCount=0, FastMs=0;
    int32 CatchAt=0, FedAt=-2000, SurgeAtMs=-2000;
    FString Message;
private:
    void SenseShore();
    void PlaceAt(int32 At);
    bool StoreShore();
    bool Restore();
    void ReadJournal();
    void WriteJournal();
    bool FlameVisible=true;
    UPROPERTY() TArray<TObjectPtr<AActor>> Flames;
    TUniquePtr<lake::Expedition> Session;
    double StartedAt = 0;
    UPROPERTY() TObjectPtr<UWarmthComponent> Warmth;
    UPROPERTY() TArray<TObjectPtr<AFishingSpotBase>> Spots;
    UPROPERTY() TObjectPtr<AFishingRodBase> Rod;
    UPROPERTY() TObjectPtr<ACampfire> Camp;
};

UCLASS()
class ALakeController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void SetupInputComponent() override;
    virtual void BeginPlay() override;
    virtual void PlayerTick(float DeltaTime) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> RodImages;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> FishImages;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> HudImages;
private:
    void Act(uint8 Action);
    UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;
    UPROPERTY() TArray<TObjectPtr<UInputAction>> Actions;
    TSharedPtr<SWidget> Overlay;
};

UCLASS()
class ALakeGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ALakeGameMode();
};
