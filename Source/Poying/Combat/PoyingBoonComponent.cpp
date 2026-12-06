#include "Combat/PoyingBoonComponent.h"

UPoyingBoonComponent::UPoyingBoonComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

bool UPoyingBoonComponent::AddBoon(UPoyingBoonDataAsset* BoonAsset)
{
    if (!BoonAsset)
    {
        return false;
    }

    const int32 CurrentStacks = GetBoonStackCount(BoonAsset);
    if (CurrentStacks >= FMath::Max(1, BoonAsset->MaxStacks))
    {
        return false;
    }

    ActiveBoons.Add(BoonAsset);
    OnBoonAdded.Broadcast(BoonAsset);
    return true;
}

void UPoyingBoonComponent::ClearAllBoons()
{
    ActiveBoons.Reset();
}

int32 UPoyingBoonComponent::GetBoonStackCount(const UPoyingBoonDataAsset* BoonAsset) const
{
    if (!BoonAsset)
    {
        return 0;
    }
    int32 Count = 0;
    for (const TObjectPtr<UPoyingBoonDataAsset>& Entry : ActiveBoons)
    {
        if (Entry.Get() == BoonAsset)
        {
            ++Count;
        }
    }
    return Count;
}

TArray<UPoyingBoonDataAsset*> UPoyingBoonComponent::RollThreeChoices(const TArray<UPoyingBoonDataAsset*>& BoonPool) const
{
    TArray<UPoyingBoonDataAsset*> Eligible;
    for (UPoyingBoonDataAsset* Candidate : BoonPool)
    {
        if (Candidate && GetBoonStackCount(Candidate) < FMath::Max(1, Candidate->MaxStacks))
        {
            Eligible.AddUnique(Candidate);
        }
    }

    // Fisher-Yates shuffle for fair non-duplicate 3-choice selection
    for (int32 i = Eligible.Num() - 1; i > 0; --i)
    {
        const int32 SwapIdx = FMath::RandRange(0, i);
        Eligible.Swap(i, SwapIdx);
    }

    if (Eligible.Num() > 3)
    {
        Eligible.SetNum(3);
    }
    return Eligible;
}

camp::BoonId UPoyingBoonComponent::MapTagToCoreBoon(const FGameplayTag& Tag)
{
    const FName Name = Tag.GetTagName();
    if (Name == TEXT("Boon.GaleBladeWave"))    return camp::BoonId::GaleBladeWave;
    if (Name == TEXT("Boon.ThunderJustDodge")) return camp::BoonId::ThunderJustDodge;
    if (Name == TEXT("Boon.IronParryShock"))   return camp::BoonId::IronParryShock;
    if (Name == TEXT("Boon.ChainFireOil"))     return camp::BoonId::ChainFireOil;
    if (Name == TEXT("Boon.BloodlustCombo"))   return camp::BoonId::BloodlustCombo;
    if (Name == TEXT("Boon.HeavyGuardCrusher"))return camp::BoonId::HeavyGuardCrusher;
    return camp::BoonId::None;
}

camp::BoonModifiers UPoyingBoonComponent::ComputeCoreModifiers(int32 CurrentCombo) const
{
    std::vector<camp::BoonId> Ids;
    Ids.reserve(ActiveBoons.Num());
    for (const TObjectPtr<UPoyingBoonDataAsset>& Boon : ActiveBoons)
    {
        if (Boon)
        {
            Ids.push_back(MapTagToCoreBoon(Boon->BoonTag));
        }
    }
    return camp::aggregateBoons(Ids, CurrentCombo);
}

float UPoyingBoonComponent::GetAttackSpeedScale(int32 CurrentCombo) const
{
    float Scale = ComputeCoreModifiers(CurrentCombo).attackSpeedScale;
    for (const TObjectPtr<UPoyingBoonDataAsset>& Boon : ActiveBoons)
    {
        if (Boon) Scale += Boon->AttackSpeedBonus;
    }
    return FMath::Clamp(Scale, 0.5f, 2.5f);
}

float UPoyingBoonComponent::GetMusouGainScale(int32 CurrentCombo) const
{
    float Scale = ComputeCoreModifiers(CurrentCombo).musouGainScale;
    for (const TObjectPtr<UPoyingBoonDataAsset>& Boon : ActiveBoons)
    {
        if (Boon) Scale += Boon->MusouGainBonus;
    }
    return FMath::Clamp(Scale, 0.5f, 3.0f);
}

float UPoyingBoonComponent::GetHeavyDamageScale() const
{
    float Scale = ComputeCoreModifiers(0).heavyDamageScale;
    for (const TObjectPtr<UPoyingBoonDataAsset>& Boon : ActiveBoons)
    {
        if (Boon) Scale += Boon->HeavyDamageBonus;
    }
    return FMath::Clamp(Scale, 0.5f, 3.0f);
}

float UPoyingBoonComponent::GetParryRadiusBonusCm() const
{
    return ComputeCoreModifiers(0).parryRadiusBonus * 100.f;
}
