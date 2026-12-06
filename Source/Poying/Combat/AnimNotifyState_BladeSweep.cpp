#include "Combat/AnimNotifyState_BladeSweep.h"
#include "Combat/PoyingBladeTraceComponent.h"
#include "Components/SkeletalMeshComponent.h"

void UAnimNotifyState_BladeSweep::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
    if (MeshComp && MeshComp->GetOwner())
    {
        if (UPoyingBladeTraceComponent* Trace = MeshComp->GetOwner()->FindComponentByClass<UPoyingBladeTraceComponent>())
        {
            Trace->BeginBladeSweep();
        }
    }
}

void UAnimNotifyState_BladeSweep::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);
    if (MeshComp && MeshComp->GetOwner())
    {
        if (UPoyingBladeTraceComponent* Trace = MeshComp->GetOwner()->FindComponentByClass<UPoyingBladeTraceComponent>())
        {
            Trace->EndBladeSweep();
        }
    }
}
