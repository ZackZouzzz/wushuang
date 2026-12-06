#include "Characters/PoyingCharacterBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    const FLinearColor PoyingWeaponSteelGoldColor(0.76f, 0.72f, 0.56f, 1.f);
    const FLinearColor PoyingHitFlashWhiteColor(3.0f, 3.0f, 3.0f, 1.f);
}

APoyingCharacterBase::APoyingCharacterBase()
{
    PrimaryActorTick.bCanEverTick = true;

    // Never let character capsules block the camera spring arm during 30-enemy crowd combat.
    if (UCapsuleComponent* Capsule = GetCapsuleComponent())
    {
        Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    }

    if (USkeletalMeshComponent* SkelMesh = GetMesh())
    {
        SkelMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    }

    BodyVisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyVisualMesh"));
    BodyVisualMesh->SetupAttachment(RootComponent);
    BodyVisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BodyVisualMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    BodyVisualMesh->SetRelativeLocation(FVector(0.f, 0.f, -5.f));
    BodyVisualMesh->SetRelativeScale3D(FVector(0.58f, 0.58f, 1.65f));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMeshFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    if (CylinderMeshFinder.Succeeded())
    {
        BodyVisualMesh->SetStaticMesh(CylinderMeshFinder.Object);
    }

    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMeshFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (CubeMeshFinder.Succeeded())
    {
        DefaultCubeMesh = CubeMeshFinder.Object;
    }

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (BasicMatFinder.Succeeded())
    {
        SilhouetteBaseMaterial = BasicMatFinder.Object;
    }

    PrimaryWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PrimaryWeaponMesh"));
    PrimaryWeaponMesh->SetupAttachment(RootComponent);
    PrimaryWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PrimaryWeaponMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    PrimaryWeaponMesh->SetRelativeLocation(FVector(65.f, 38.f, 18.f));
    PrimaryWeaponMesh->SetRelativeScale3D(FVector(1.9f, 0.08f, 0.14f));
    if (DefaultCubeMesh)
    {
        PrimaryWeaponMesh->SetStaticMesh(DefaultCubeMesh);
    }

    SecondaryWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SecondaryWeaponMesh"));
    SecondaryWeaponMesh->SetupAttachment(GetMesh(), SecondaryWeaponSocketName);
    SecondaryWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SecondaryWeaponMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
}

void APoyingCharacterBase::BeginPlay()
{
    Super::BeginPlay();
    CurrentHP = MaxHP;

    const bool bHasSkeletalMesh = (GetMesh() != nullptr && GetMesh()->GetSkeletalMeshAsset() != nullptr);

    if (BodyVisualMesh)
    {
        BodyVisualMesh->SetVisibility(!bHasSkeletalMesh);
    }

    if (PrimaryWeaponMesh)
    {
        if (bHasSkeletalMesh)
        {
            PrimaryWeaponMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, PrimaryWeaponSocketName);
        }
        else
        {
            PrimaryWeaponMesh->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
            PrimaryWeaponMesh->SetRelativeLocation(FVector(65.f, 38.f, 18.f));
            PrimaryWeaponMesh->SetRelativeRotation(FRotator::ZeroRotator);
            PrimaryWeaponMesh->SetRelativeScale3D(FVector(1.9f, 0.08f, 0.14f));
        }
    }

    if (SecondaryWeaponMesh && bHasSkeletalMesh)
    {
        SecondaryWeaponMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, SecondaryWeaponSocketName);
    }

    SetSilhouetteColor(BaseSilhouetteColor);
}

void APoyingCharacterBase::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    // Count down local hitstop using unscaled real delta time so CustomTimeDilation recovers accurately.
    const float RealDelta = static_cast<float>(FApp::GetDeltaTime());
    if (HitstopRemainingRealSeconds > 0.f)
    {
        HitstopRemainingRealSeconds -= RealDelta;
        if (HitstopRemainingRealSeconds <= 0.f)
        {
            HitstopRemainingRealSeconds = 0.f;
            CustomTimeDilation = 1.f;
        }
    }

    if (HitFlashRemainingSeconds > 0.f)
    {
        HitFlashRemainingSeconds = FMath::Max(0.f, HitFlashRemainingSeconds - RealDelta);
        const bool bStillFlashing = (HitFlashRemainingSeconds > 0.f);
        if (USkeletalMeshComponent* SkelMesh = GetMesh())
        {
            SkelMesh->SetScalarParameterValueOnMaterials(TEXT("HitFlash"), bStillFlashing ? 1.f : 0.f);
        }
        if (BodyVisualMID)
        {
            const FLinearColor ActiveColor = bStillFlashing ? PoyingHitFlashWhiteColor : BaseSilhouetteColor;
            BodyVisualMID->SetVectorParameterValue(TEXT("Color"), ActiveColor);
            BodyVisualMID->SetVectorParameterValue(TEXT("BaseColor"), ActiveColor);
        }
    }
}

void APoyingCharacterBase::ApplyLocalHitstop(float DurationSeconds, float Dilation)
{
    if (DurationSeconds <= 0.f)
    {
        return;
    }
    HitstopRemainingRealSeconds = FMath::Max(HitstopRemainingRealSeconds, DurationSeconds);
    CustomTimeDilation = FMath::Clamp(Dilation, 0.01f, 1.f);
}

void APoyingCharacterBase::TriggerHitFlash(float DurationSeconds)
{
    if (DurationSeconds <= 0.f)
    {
        return;
    }
    HitFlashRemainingSeconds = FMath::Max(HitFlashRemainingSeconds, DurationSeconds);
    if (USkeletalMeshComponent* SkelMesh = GetMesh())
    {
        SkelMesh->SetScalarParameterValueOnMaterials(TEXT("HitFlash"), 1.f);
    }
    if (BodyVisualMID)
    {
        BodyVisualMID->SetVectorParameterValue(TEXT("Color"), PoyingHitFlashWhiteColor);
        BodyVisualMID->SetVectorParameterValue(TEXT("BaseColor"), PoyingHitFlashWhiteColor);
    }
}

void APoyingCharacterBase::SetSilhouetteColor(FLinearColor NewColor)
{
    BaseSilhouetteColor = NewColor;

    UMaterialInterface* BaseMat = SilhouetteBaseMaterial.Get();
    if (!BaseMat)
    {
        BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        SilhouetteBaseMaterial = BaseMat;
    }

    if (BodyVisualMesh && BaseMat)
    {
        if (!BodyVisualMID)
        {
            BodyVisualMID = UMaterialInstanceDynamic::Create(BaseMat, this);
        }
        if (BodyVisualMID)
        {
            const FLinearColor ActiveColor = (HitFlashRemainingSeconds > 0.f) ? PoyingHitFlashWhiteColor : BaseSilhouetteColor;
            BodyVisualMID->SetVectorParameterValue(TEXT("Color"), ActiveColor);
            BodyVisualMID->SetVectorParameterValue(TEXT("BaseColor"), ActiveColor);
            BodyVisualMesh->SetMaterial(0, BodyVisualMID);
        }
    }

    if (PrimaryWeaponMesh && BaseMat)
    {
        if (!WeaponVisualMID)
        {
            WeaponVisualMID = UMaterialInstanceDynamic::Create(BaseMat, this);
        }
        if (WeaponVisualMID)
        {
            WeaponVisualMID->SetVectorParameterValue(TEXT("Color"), PoyingWeaponSteelGoldColor);
            WeaponVisualMID->SetVectorParameterValue(TEXT("BaseColor"), PoyingWeaponSteelGoldColor);
            PrimaryWeaponMesh->SetMaterial(0, WeaponVisualMID);
        }
    }
}

void APoyingCharacterBase::Heal(int32 Amount)
{
    if (Amount > 0 && IsAlive())
    {
        CurrentHP = FMath::Clamp(CurrentHP + Amount, 0, MaxHP);
    }
}

void APoyingCharacterBase::SetCurrentHP(int32 NewHP)
{
    CurrentHP = FMath::Clamp(NewHP, 0, MaxHP);
}
