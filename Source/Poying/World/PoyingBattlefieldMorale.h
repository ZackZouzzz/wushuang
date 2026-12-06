#pragma once

#include <algorithm>

struct FPoyingBattlefieldMorale
{
    float AllyMorale = 50.f;
    float EnemyMorale = 50.f;
    bool bEnemyRoutTriggered = false;
    bool bAllySurgeTriggered = false;

    void Reset()
    {
        AllyMorale = 50.f;
        EnemyMorale = 50.f;
        bEnemyRoutTriggered = false;
        bAllySurgeTriggered = false;
    }

    void OnEnemyDefeated(bool bIsElite, bool bIsGeneral)
    {
        if (bIsGeneral)
        {
            ApplyDelta(25.f, -35.f);
        }
        else if (bIsElite)
        {
            ApplyDelta(8.f, -10.f);
        }
        else
        {
            ApplyDelta(1.5f, -2.0f);
        }
    }

    void OnBannerCaptured()
    {
        ApplyDelta(18.f, -22.f);
    }

    void OnHeroDamaged()
    {
        ApplyDelta(-4.f, 3.0f);
    }

    float GetMoraleDamageMultiplier() const
    {
        return AllyMorale >= 80.f ? 1.15f : 1.0f;
    }

    bool ShouldTriggerEnemyCollapse() const
    {
        return EnemyMorale <= 25.f && !bEnemyRoutTriggered;
    }

private:
    void ApplyDelta(float AllyDelta, float EnemyDelta)
    {
        AllyMorale = std::clamp(AllyMorale + AllyDelta, 0.f, 100.f);
        EnemyMorale = std::clamp(EnemyMorale + EnemyDelta, 0.f, 100.f);
        if (AllyMorale >= 80.f)
        {
            bAllySurgeTriggered = true;
        }
    }
};
