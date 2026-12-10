#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Data/PoyingMoveDataAsset.h"
#include "PoyingAnimNotifyState_CombatVfx.generated.h"

UCLASS(meta = (DisplayName = "Poying Combat VFX"))
class POYING_API UAnimNotifyState_PoyingCombatVfx : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX")
    EPoyingMoveType MoveType = EPoyingMoveType::Light;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX")
    bool bSpawnSlashArc = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Poying|VFX")
    bool bEnableWeaponTrail = true;

    virtual void NotifyBegin(
        USkeletalMeshComponent* MeshComp,
        UAnimSequenceBase* Animation,
        float TotalDuration,
        const FAnimNotifyEventReference& EventReference) override;

    virtual void NotifyEnd(
        USkeletalMeshComponent* MeshComp,
        UAnimSequenceBase* Animation,
        const FAnimNotifyEventReference& EventReference) override;

    virtual FString GetNotifyName_Implementation() const override;
};
