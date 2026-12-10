#include "Combat/PoyingAnimNotifyState_CombatVfx.h"
#include "Combat/PoyingVfxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

void UAnimNotifyState_PoyingCombatVfx::NotifyBegin(
    USkeletalMeshComponent* MeshComp,
    UAnimSequenceBase* Animation,
    float TotalDuration,
    const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    if (!MeshComp)
    {
        return;
    }

    AActor* Owner = MeshComp->GetOwner();
    if (!Owner)
    {
        return;
    }

    if (UPoyingVfxComponent* VfxComp = Owner->FindComponentByClass<UPoyingVfxComponent>())
    {
        if (bEnableWeaponTrail)
        {
            VfxComp->StartWeaponTrail(MoveType);
        }
        if (bSpawnSlashArc)
        {
            VfxComp->SpawnMoveSlashArc(MoveType);
        }
    }
}

void UAnimNotifyState_PoyingCombatVfx::NotifyEnd(
    USkeletalMeshComponent* MeshComp,
    UAnimSequenceBase* Animation,
    const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    if (!MeshComp)
    {
        return;
    }

    AActor* Owner = MeshComp->GetOwner();
    if (!Owner)
    {
        return;
    }

    if (bEnableWeaponTrail)
    {
        if (UPoyingVfxComponent* VfxComp = Owner->FindComponentByClass<UPoyingVfxComponent>())
        {
            VfxComp->StopWeaponTrail();
        }
    }
}

FString UAnimNotifyState_PoyingCombatVfx::GetNotifyName_Implementation() const
{
    const UEnum* EnumPtr = StaticEnum<EPoyingMoveType>();
    const FString MoveName = EnumPtr ? EnumPtr->GetNameStringByValue(static_cast<int64>(MoveType)) : TEXT("Move");
    return FString::Printf(TEXT("Poying VFX (%s)"), *MoveName);
}
