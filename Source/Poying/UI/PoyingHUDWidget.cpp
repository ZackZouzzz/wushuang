#include "UI/PoyingHUDWidget.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"

void UPoyingHUDWidget::BindToHero(APoyingHeroCharacter* Hero)
{
    BoundHero = Hero;
    if (!Hero)
    {
        return;
    }

    UpdateWeaponStyle(Hero->GetWeaponStyle());

    if (UPoyingCombatComponent* Combat = Hero->FindComponentByClass<UPoyingCombatComponent>())
    {
        BoundCombat = Combat;
        Combat->OnCalloutTriggered.AddUniqueDynamic(this, &UPoyingHUDWidget::HandleCombatCallout);
        Combat->OnHitConfirmed.AddUniqueDynamic(this, &UPoyingHUDWidget::HandleCombatHit);
        UpdateHeroVitals(Hero->GetCurrentHP(), Hero->GetMaxHP(), Combat->GetMusouPercent());
        UpdateCombo(Combat->GetComboCount());
    }
    else
    {
        UpdateHeroVitals(Hero->GetCurrentHP(), Hero->GetMaxHP(), 0.f);
    }
}

void UPoyingHUDWidget::UpdateHeroVitals(int32 CurrentHP, int32 MaxHP, float MusouPercent)
{
    if (HealthBar)
    {
        const float Ratio = MaxHP > 0 ? static_cast<float>(CurrentHP) / static_cast<float>(MaxHP) : 0.f;
        HealthBar->SetPercent(FMath::Clamp(Ratio, 0.f, 1.f));
    }
    if (MusouBar)
    {
        MusouBar->SetPercent(FMath::Clamp(MusouPercent, 0.f, 1.f));
    }
}

void UPoyingHUDWidget::UpdateCombo(int32 ComboCount)
{
    if (ComboText)
    {
        if (ComboCount > 1)
        {
            ComboText->SetVisibility(ESlateVisibility::HitTestInvisible);
            ComboText->SetText(FText::FromString(FString::Printf(TEXT("%d 连击"), ComboCount)));
        }
        else
        {
            ComboText->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
}

void UPoyingHUDWidget::UpdateBossBar(bool bVisible, const FText& BossName, float HealthPercent)
{
    const ESlateVisibility Vis = bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
    if (BossHealthBar)
    {
        BossHealthBar->SetVisibility(Vis);
        BossHealthBar->SetPercent(FMath::Clamp(HealthPercent, 0.f, 1.f));
    }
    if (BossNameText)
    {
        BossNameText->SetVisibility(Vis);
        BossNameText->SetText(BossName);
    }
}

void UPoyingHUDWidget::UpdateStageObjective(const FText& ObjectiveText)
{
    if (StageObjectiveText)
    {
        StageObjectiveText->SetText(ObjectiveText);
    }
}

void UPoyingHUDWidget::UpdateWeaponStyle(EPoyingWeaponStyle Style)
{
    if (WeaponStyleText)
    {
        WeaponStyleText->SetText(Style == EPoyingWeaponStyle::TwinHalberd
            ? NSLOCTEXT("PoyingHUD", "StyleHalberd", "烈风双戟")
            : NSLOCTEXT("PoyingHUD", "StyleGuandao", "青龙长刀"));
    }
}

void UPoyingHUDWidget::ShowCallout(EPoyingCalloutType CalloutType, float DurationSeconds)
{
    FText Label;
    switch (CalloutType)
    {
    case EPoyingCalloutType::JustDodge:  Label = NSLOCTEXT("PoyingHUD", "CalloutJustDodge", "看破瞬闪！"); break;
    case EPoyingCalloutType::Deflect:    Label = NSLOCTEXT("PoyingHUD", "CalloutDeflect", "挥刀断矢！"); break;
    case EPoyingCalloutType::Explosion:  Label = NSLOCTEXT("PoyingHUD", "CalloutExplosion", "火油破阵！"); break;
    case EPoyingCalloutType::GuardBreak: Label = NSLOCTEXT("PoyingHUD", "CalloutGuardBreak", "破盾硬直！"); break;
    case EPoyingCalloutType::Parry:      Label = NSLOCTEXT("PoyingHUD", "CalloutParry", "铁壁弹反！"); break;
    case EPoyingCalloutType::AirSlam:    Label = NSLOCTEXT("PoyingHUD", "CalloutAirSlam", "裂地重劈！"); break;
    case EPoyingCalloutType::BossSlain:  Label = NSLOCTEXT("PoyingHUD", "CalloutBossSlain", "敌将讨取！"); break;
    default:                             Label = FText::GetEmpty(); break;
    }

    if (CalloutText)
    {
        CalloutText->SetText(Label);
        CalloutText->SetVisibility(Label.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    }

    BP_OnCalloutShown(CalloutType, Label, DurationSeconds);
}

void UPoyingHUDWidget::HandleCombatCallout(EPoyingCalloutType Callout, float Duration)
{
    ShowCallout(Callout, Duration);
}

void UPoyingHUDWidget::HandleCombatHit(AActor* Target, int32 Damage, bool bBlocked)
{
    if (BoundHero.IsValid() && BoundCombat.IsValid())
    {
        UpdateHeroVitals(BoundHero->GetCurrentHP(), BoundHero->GetMaxHP(), BoundCombat->GetMusouPercent());
        UpdateCombo(BoundCombat->GetComboCount());
    }
}
