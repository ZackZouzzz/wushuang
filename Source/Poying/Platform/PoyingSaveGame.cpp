#include "Platform/PoyingSaveGame.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    int32 EvaluateRankPriority(const FString& RankLetter)
    {
        const FString Normalized = RankLetter.TrimStartAndEnd().ToUpper();
        if (Normalized == TEXT("S"))
        {
            return 3;
        }
        if (Normalized == TEXT("A"))
        {
            return 2;
        }
        if (Normalized == TEXT("B"))
        {
            return 1;
        }
        return 0;
    }
}

UPoyingSaveGame* UPoyingSaveGame::LoadOrCreate()
{
    if (UGameplayStatics::DoesSaveGameExist(CampaignSlotName, UserIndex))
    {
        if (UPoyingSaveGame* Loaded = Cast<UPoyingSaveGame>(UGameplayStatics::LoadGameFromSlot(CampaignSlotName, UserIndex)))
        {
            return Loaded;
        }
    }

    return Cast<UPoyingSaveGame>(UGameplayStatics::CreateSaveGameObject(UPoyingSaveGame::StaticClass()));
}

void UPoyingSaveGame::RecordCampaignVictory(
    const FString& MapName,
    int32 Kills,
    int32 MaxCombo,
    float ElapsedSeconds,
    const FString& RankLetter)
{
    UPoyingSaveGame* SaveObj = LoadOrCreate();
    if (!SaveObj)
    {
        return;
    }

    SaveObj->TotalLifetimeKOs += FMath::Max(0, Kills);
    SaveObj->BestLifetimeCombo = FMath::Max(SaveObj->BestLifetimeCombo, FMath::Max(0, MaxCombo));
    ++SaveObj->CampaignClears;

    if (!MapName.IsEmpty())
    {
        const FString NormalizedRank = RankLetter.TrimStartAndEnd().ToUpper();
        const int32 IncomingPriority = EvaluateRankPriority(NormalizedRank);
        const FString* ExistingRank = SaveObj->BestMapRanks.Find(MapName);
        const int32 ExistingPriority = ExistingRank ? EvaluateRankPriority(*ExistingRank) : -1;

        if (!ExistingRank || IncomingPriority > ExistingPriority)
        {
            if (IncomingPriority > 0 || (!ExistingRank && !NormalizedRank.IsEmpty()))
            {
                SaveObj->BestMapRanks.Add(MapName, NormalizedRank);
            }
        }

        if (ElapsedSeconds > 0.f)
        {
            const float* ExistingTime = SaveObj->BestMapTimes.Find(MapName);
            if (!ExistingTime || *ExistingTime <= 0.f || ElapsedSeconds < *ExistingTime)
            {
                SaveObj->BestMapTimes.Add(MapName, ElapsedSeconds);
            }
        }
    }

    UGameplayStatics::SaveGameToSlot(SaveObj, CampaignSlotName, UserIndex);
}

FString UPoyingSaveGame::GetRankForMap(const FString& MapName) const
{
    if (const FString* FoundRank = BestMapRanks.Find(MapName))
    {
        if (!FoundRank->IsEmpty())
        {
            return *FoundRank;
        }
    }
    return TEXT("-");
}
