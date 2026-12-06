#include "Combat/AnimNotifyState_AttackTelegraph.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Components/SkeletalMeshComponent.h"

void UAnimNotifyState_AttackTelegraph::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
    if (MeshComp)
    {
        if (APoyingEnemyCharacter* Enemy = Cast<APoyingEnemyCharacter>(MeshComp->GetOwner()))
        {
            Enemy->SetAttackTelegraphActive(true);
        }
    }
}

void UAnimNotifyState_AttackTelegraph::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);
    if (MeshComp)
    {
        if (APoyingEnemyCharacter* Enemy = Cast<APoyingEnemyCharacter>(MeshComp->GetOwner()))
        {
            Enemy->SetAttackTelegraphActive(false);
            if (PostAttackVulnerableSeconds > 0.f)
            {
                Enemy->SetVulnerableWindow(PostAttackVulnerableSeconds);
            }
        }
    }
}
