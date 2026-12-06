#include "Combat/AnimNotifyState_ComboWindow.h"
#include "Combat/PoyingCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

void UAnimNotifyState_ComboWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
    if (MeshComp && MeshComp->GetOwner())
    {
        if (UPoyingCombatComponent* Combat = MeshComp->GetOwner()->FindComponentByClass<UPoyingCombatComponent>())
        {
            Combat->SetComboWindowOpen(true);
        }
    }
}

void UAnimNotifyState_ComboWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);
    if (MeshComp && MeshComp->GetOwner())
    {
        if (UPoyingCombatComponent* Combat = MeshComp->GetOwner()->FindComponentByClass<UPoyingCombatComponent>())
        {
            Combat->SetComboWindowOpen(false);
        }
    }
}
