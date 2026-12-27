#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "LakeSave.generated.h"

UCLASS()
class ULakeSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 DayId = 14;
    UPROPERTY() int32 SchemaVersion = 1;
    UPROPERTY() int32 ContentRevision = 1;
    UPROPERTY() int32 Generation = 0;
    UPROPERTY() int32 ElapsedMs = 0;
    UPROPERTY() int32 Warmth = 0;
    UPROPERTY() int32 Wood = 0;
    UPROPERTY() int32 FireMs = 0;
    UPROPERTY() int32 PlayerAnchor = 0;
    UPROPERTY() int32 NextBiteSeed = 0;
    UPROPERTY() TArray<int32> Caught;
    UPROPERTY() TArray<int32> Delivered;
};

UCLASS()
class ULakeJournal : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 BestGrams=0;
    UPROPERTY() int32 BestCount=0;
    UPROPERTY() int32 FastMs=0;
};
