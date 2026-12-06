#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PoyingPlatformSubsystem.generated.h"

class UPoyingSaveGame;

UENUM(BlueprintType)
enum class EPoyingAchievementId : uint8
{
    FirstSweep    UMETA(DisplayName = "ACH_FIRST_SWEEP"),
    ShieldBreaker UMETA(DisplayName = "ACH_SHIELD_BREAKER"),
    ArrowSplitter UMETA(DisplayName = "ACH_ARROW_SPLITTER"),
    JustDodge     UMETA(DisplayName = "ACH_JUST_DODGE"),
    OilBlast      UMETA(DisplayName = "ACH_OIL_BLAST"),
    BannerTaken   UMETA(DisplayName = "ACH_BANNER_TAKEN"),
    CampCleared   UMETA(DisplayName = "ACH_CAMP_CLEARED"),
    RankS         UMETA(DisplayName = "ACH_RANK_S")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPoyingAchievementUnlocked, EPoyingAchievementId, AchievementId, FName, ApiName);

UCLASS()
class POYING_API UPoyingPlatformSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category = "Poying|Save")
    void SaveProfile();

    UFUNCTION(BlueprintPure, Category = "Poying|Save")
    UPoyingSaveGame* GetSaveData() const { return SaveData; }

    UFUNCTION(BlueprintCallable, Category = "Poying|Steam")
    bool UnlockAchievement(EPoyingAchievementId AchievementId);

    UFUNCTION(BlueprintPure, Category = "Poying|Steam")
    bool IsAchievementUnlocked(EPoyingAchievementId AchievementId) const;

    UFUNCTION(BlueprintCallable, Category = "Poying|Settings")
    void SetLanguageEnglish(bool bEnglish);

    UFUNCTION(BlueprintCallable, Category = "Poying|Settings")
    void ApplyDisplaySettings(EWindowMode::Type WindowMode, FIntPoint Resolution, float FrameRateLimit, bool bVSync, int32 QualityTier);

    UFUNCTION(BlueprintCallable, Category = "Poying|Feedback")
    void PlayControllerRumble(float Intensity, float DurationSeconds);

    UFUNCTION(BlueprintCallable, Category = "Poying|Progress")
    void RecordCampaignResult(int32 RankGrade, float ClearTimeSeconds, int32 MaxCombo, int32 Kills);

    UPROPERTY(BlueprintAssignable, Category = "Poying|Steam")
    FOnPoyingAchievementUnlocked OnAchievementUnlocked;

private:
    static FName GetAchievementApiName(EPoyingAchievementId AchievementId);
    void InitSteamDynamicBridge();
    void ShutdownSteamDynamicBridge();
    void PushSteamAchievement(FName ApiName);

    UPROPERTY()
    TObjectPtr<UPoyingSaveGame> SaveData;

    void* SteamDllHandle = nullptr;
    bool bSteamActive = false;
};
