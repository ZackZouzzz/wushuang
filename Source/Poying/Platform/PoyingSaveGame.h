#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "PoyingSaveGame.generated.h"

UCLASS()
class POYING_API UPoyingSaveGame : public USaveGame
{
    GENERATED_BODY()

public:
    static inline const FString SlotName = TEXT("PoyingSave_v1");
    static inline const FString CampaignSlotName = TEXT("PoyingCampaignSave");
    static constexpr int32 UserIndex = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Poying|Save")
    int32 TotalLifetimeKOs = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Poying|Save")
    int32 BestLifetimeCombo = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Poying|Save")
    int32 CampaignClears = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Poying|Save")
    TMap<FString, FString> BestMapRanks;

    UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Poying|Save")
    TMap<FString, float> BestMapTimes;

    static UPoyingSaveGame* LoadOrCreate();

    static void RecordCampaignVictory(
        const FString& MapName,
        int32 Kills,
        int32 MaxCombo,
        float ElapsedSeconds,
        const FString& RankLetter);

    UFUNCTION(BlueprintPure, Category = "Poying|Save")
    FString GetRankForMap(const FString& MapName) const;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Progress")
    TSet<FName> UnlockedAchievements;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Progress")
    int32 BestRankGrade = 0;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Progress")
    float BestCampaignSeconds = 0.f;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Progress")
    int32 BestCombo = 0;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Progress")
    int32 TotalKills = 0;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Settings")
    bool bEnglishLanguage = false;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Settings")
    float MouseSensitivity = 1.f;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Settings")
    bool bInvertLookY = false;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Settings")
    bool bSoftLockEnabled = true;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Settings")
    bool bShowDamagePopups = true;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Settings")
    float CameraShakeScale = 1.f;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Settings")
    float GamepadRumbleScale = 1.f;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Audio")
    float MasterVolume = 1.f;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Audio")
    float BgmVolume = 0.8f;

    UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Poying|Save|Audio")
    float SfxVolume = 1.f;
};
