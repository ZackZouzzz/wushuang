#include "Platform/PoyingPlatformSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformProcess.h"
#include "Internationalization/Internationalization.h"
#include "Kismet/GameplayStatics.h"
#include "Platform/PoyingSaveGame.h"

void UPoyingPlatformSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    if (UGameplayStatics::DoesSaveGameExist(UPoyingSaveGame::SlotName, UPoyingSaveGame::UserIndex))
    {
        SaveData = Cast<UPoyingSaveGame>(UGameplayStatics::LoadGameFromSlot(UPoyingSaveGame::SlotName, UPoyingSaveGame::UserIndex));
    }
    if (!SaveData)
    {
        SaveData = Cast<UPoyingSaveGame>(UGameplayStatics::CreateSaveGameObject(UPoyingSaveGame::StaticClass()));
    }

    if (SaveData)
    {
        SetLanguageEnglish(SaveData->bEnglishLanguage);
    }

    InitSteamDynamicBridge();
}

void UPoyingPlatformSubsystem::Deinitialize()
{
    SaveProfile();
    ShutdownSteamDynamicBridge();
    Super::Deinitialize();
}

void UPoyingPlatformSubsystem::SaveProfile()
{
    if (SaveData)
    {
        UGameplayStatics::SaveGameToSlot(SaveData, UPoyingSaveGame::SlotName, UPoyingSaveGame::UserIndex);
    }
}

FName UPoyingPlatformSubsystem::GetAchievementApiName(EPoyingAchievementId AchievementId)
{
    switch (AchievementId)
    {
    case EPoyingAchievementId::FirstSweep:    return TEXT("ACH_FIRST_SWEEP");
    case EPoyingAchievementId::ShieldBreaker: return TEXT("ACH_SHIELD_BREAKER");
    case EPoyingAchievementId::ArrowSplitter: return TEXT("ACH_ARROW_SPLITTER");
    case EPoyingAchievementId::JustDodge:     return TEXT("ACH_JUST_DODGE");
    case EPoyingAchievementId::OilBlast:      return TEXT("ACH_OIL_BLAST");
    case EPoyingAchievementId::BannerTaken:   return TEXT("ACH_BANNER_TAKEN");
    case EPoyingAchievementId::CampCleared:   return TEXT("ACH_CAMP_CLEARED");
    case EPoyingAchievementId::RankS:         return TEXT("ACH_RANK_S");
    default:                                  return NAME_None;
    }
}

bool UPoyingPlatformSubsystem::UnlockAchievement(EPoyingAchievementId AchievementId)
{
    const FName ApiName = GetAchievementApiName(AchievementId);
    if (!SaveData || ApiName.IsNone() || SaveData->UnlockedAchievements.Contains(ApiName))
    {
        return false;
    }

    SaveData->UnlockedAchievements.Add(ApiName);
    SaveProfile();
    PushSteamAchievement(ApiName);
    OnAchievementUnlocked.Broadcast(AchievementId, ApiName);
    return true;
}

bool UPoyingPlatformSubsystem::IsAchievementUnlocked(EPoyingAchievementId AchievementId) const
{
    const FName ApiName = GetAchievementApiName(AchievementId);
    return SaveData && SaveData->UnlockedAchievements.Contains(ApiName);
}

void UPoyingPlatformSubsystem::SetLanguageEnglish(bool bEnglish)
{
    if (SaveData)
    {
        SaveData->bEnglishLanguage = bEnglish;
    }
    FInternationalization::Get().SetCurrentCulture(bEnglish ? TEXT("en") : TEXT("zh-Hans"));
}

void UPoyingPlatformSubsystem::ApplyDisplaySettings(EWindowMode::Type WindowMode, FIntPoint Resolution, float FrameRateLimit, bool bVSync, int32 QualityTier)
{
    if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
    {
        Settings->SetFullscreenMode(WindowMode);
        if (Resolution.X >= 800 && Resolution.Y >= 600)
        {
            Settings->SetScreenResolution(Resolution);
        }
        Settings->SetFrameRateLimit(FMath::Max(0.f, FrameRateLimit));
        Settings->SetVSyncEnabled(bVSync);
        Settings->SetOverallScalabilityLevel(FMath::Clamp(QualityTier, 0, 3));
        Settings->ApplySettings(false);
        Settings->SaveSettings();
    }
}

void UPoyingPlatformSubsystem::PlayControllerRumble(float Intensity, float DurationSeconds)
{
    const float Scale = SaveData ? SaveData->GamepadRumbleScale : 1.f;
    const float ClampedIntensity = FMath::Clamp(Intensity * Scale, 0.f, 1.f);
    if (ClampedIntensity <= 0.01f || DurationSeconds <= 0.f)
    {
        return;
    }

    if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
    {
        PC->PlayDynamicForceFeedback(ClampedIntensity, DurationSeconds, true, true, true, true);
    }
}

void UPoyingPlatformSubsystem::RecordCampaignResult(int32 RankGrade, float ClearTimeSeconds, int32 MaxCombo, int32 Kills)
{
    if (!SaveData)
    {
        return;
    }

    SaveData->TotalKills += FMath::Max(0, Kills);
    SaveData->BestCombo = FMath::Max(SaveData->BestCombo, MaxCombo);
    SaveData->BestRankGrade = FMath::Max(SaveData->BestRankGrade, RankGrade);
    if (ClearTimeSeconds > 0.f && (SaveData->BestCampaignSeconds <= 0.f || ClearTimeSeconds < SaveData->BestCampaignSeconds))
    {
        SaveData->BestCampaignSeconds = ClearTimeSeconds;
    }
    SaveProfile();

    UnlockAchievement(EPoyingAchievementId::CampCleared);
    if (RankGrade >= 3)
    {
        UnlockAchievement(EPoyingAchievementId::RankS);
    }
}

void UPoyingPlatformSubsystem::InitSteamDynamicBridge()
{
#if PLATFORM_WINDOWS
    SteamDllHandle = FPlatformProcess::GetDllHandle(TEXT("steam_api64.dll"));
    if (!SteamDllHandle)
    {
        return;
    }

    using FnInitFlat = int (*)(char*);
    using FnInit = bool (*)();
    if (auto* InitFlat = reinterpret_cast<FnInitFlat>(FPlatformProcess::GetDllExport(SteamDllHandle, TEXT("SteamAPI_InitFlat"))))
    {
        char ErrMsg[1024]{};
        bSteamActive = (InitFlat(ErrMsg) == 0);
    }
    else if (auto* InitFn = reinterpret_cast<FnInit>(FPlatformProcess::GetDllExport(SteamDllHandle, TEXT("SteamAPI_Init"))))
    {
        bSteamActive = InitFn();
    }
#endif
}

void UPoyingPlatformSubsystem::ShutdownSteamDynamicBridge()
{
#if PLATFORM_WINDOWS
    if (SteamDllHandle)
    {
        if (bSteamActive)
        {
            using FnShutdown = void (*)();
            if (auto* ShutdownFn = reinterpret_cast<FnShutdown>(FPlatformProcess::GetDllExport(SteamDllHandle, TEXT("SteamAPI_Shutdown"))))
            {
                ShutdownFn();
            }
        }
        FPlatformProcess::FreeDllHandle(SteamDllHandle);
        SteamDllHandle = nullptr;
        bSteamActive = false;
    }
#endif
}

void UPoyingPlatformSubsystem::PushSteamAchievement(FName ApiName)
{
#if PLATFORM_WINDOWS
    if (!bSteamActive || !SteamDllHandle || ApiName.IsNone())
    {
        return;
    }

    using FnUserStats = void* (*)();
    using FnSetAch = bool (*)(void*, const char*);
    using FnStoreStats = bool (*)(void*);

    auto* GetUserStats = reinterpret_cast<FnUserStats>(FPlatformProcess::GetDllExport(SteamDllHandle, TEXT("SteamAPI_SteamUserStats_v012")));
    auto* SetAch = reinterpret_cast<FnSetAch>(FPlatformProcess::GetDllExport(SteamDllHandle, TEXT("SteamAPI_ISteamUserStats_SetAchievement")));
    auto* StoreStats = reinterpret_cast<FnStoreStats>(FPlatformProcess::GetDllExport(SteamDllHandle, TEXT("SteamAPI_ISteamUserStats_StoreStats")));

    if (GetUserStats && SetAch && StoreStats)
    {
        if (void* Stats = GetUserStats())
        {
            const FTCHARToUTF8 Utf8Name(*ApiName.ToString());
            SetAch(Stats, Utf8Name.Get());
            StoreStats(Stats);
        }
    }
#endif
}
