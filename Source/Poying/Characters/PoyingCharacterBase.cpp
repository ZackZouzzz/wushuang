#include "Characters/PoyingCharacterBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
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
    const FLinearColor PoyingHelmetCrestGoldColor(0.95f, 0.76f, 0.20f, 1.f);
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

    static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMeshFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMeshFinder(TEXT("/Engine/BasicShapes/Cone.Cone"));

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (BasicMatFinder.Succeeded())
    {
        SilhouetteBaseMaterial = BasicMatFinder.Object;
    }

    HeadVisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadVisualMesh"));
    HeadVisualMesh->SetupAttachment(RootComponent);
    HeadVisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HeadVisualMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    HeadVisualMesh->SetRelativeLocation(FVector(0.f, 0.f, 68.f));
    HeadVisualMesh->SetRelativeScale3D(FVector(0.44f, 0.44f, 0.48f));
    if (SphereMeshFinder.Succeeded())
    {
        HeadVisualMesh->SetStaticMesh(SphereMeshFinder.Object);
    }

    ShouldersVisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShouldersVisualMesh"));
    ShouldersVisualMesh->SetupAttachment(RootComponent);
    ShouldersVisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ShouldersVisualMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    ShouldersVisualMesh->SetRelativeLocation(FVector(0.f, 0.f, 34.f));
    ShouldersVisualMesh->SetRelativeScale3D(FVector(0.36f, 0.92f, 0.24f));
    if (DefaultCubeMesh)
    {
        ShouldersVisualMesh->SetStaticMesh(DefaultCubeMesh);
    }

    HelmetCrestMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HelmetCrestMesh"));
    HelmetCrestMesh->SetupAttachment(RootComponent);
    HelmetCrestMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HelmetCrestMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    HelmetCrestMesh->SetRelativeLocation(FVector(0.f, 0.f, 92.f));
    HelmetCrestMesh->SetRelativeScale3D(FVector(0.14f, 0.14f, 0.28f));
    if (ConeMeshFinder.Succeeded())
    {
        HelmetCrestMesh->SetStaticMesh(ConeMeshFinder.Object);
    }

    WeaponPivot = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponPivot"));
    WeaponPivot->SetupAttachment(RootComponent);
    WeaponPivot->SetRelativeLocation(FVector(0.f, 0.f, 18.f));

    PrimaryWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PrimaryWeaponMesh"));
    PrimaryWeaponMesh->SetupAttachment(WeaponPivot);
    PrimaryWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PrimaryWeaponMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    PrimaryWeaponMesh->SetRelativeLocation(FVector(75.f, 22.f, 0.f));
    PrimaryWeaponMesh->SetRelativeScale3D(FVector(2.1f, 0.08f, 0.14f));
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

    // Prevent per-frame GetSocketInfoByName(hand_l_weapon) warnings on characters using placeholder static meshes.
    if (SecondaryWeaponMesh && (!GetMesh() || !GetMesh()->GetSkeletalMeshAsset()))
    {
        SecondaryWeaponMesh->AttachToComponent(
            WeaponPivot ? WeaponPivot.Get() : RootComponent.Get(),
            FAttachmentTransformRules::KeepRelativeTransform);
    }

    USkeletalMeshComponent* SkelMesh = GetMesh();
    const bool bHasSkeletalMesh = (SkelMesh != nullptr && SkelMesh->GetSkeletalMeshAsset() != nullptr);

    if (BodyVisualMesh)
    {
        BodyVisualMesh->SetVisibility(!bHasSkeletalMesh);
        BodyVisualMesh->SetHiddenInGame(bHasSkeletalMesh);
    }
    if (HeadVisualMesh)
    {
        HeadVisualMesh->SetVisibility(!bHasSkeletalMesh);
        HeadVisualMesh->SetHiddenInGame(bHasSkeletalMesh);
    }
    if (ShouldersVisualMesh)
    {
        ShouldersVisualMesh->SetVisibility(!bHasSkeletalMesh);
        ShouldersVisualMesh->SetHiddenInGame(bHasSkeletalMesh);
    }
    if (HelmetCrestMesh)
    {
        HelmetCrestMesh->SetVisibility(!bHasSkeletalMesh);
        HelmetCrestMesh->SetHiddenInGame(bHasSkeletalMesh);
    }

    if (PrimaryWeaponMesh)
    {
        const UStaticMesh* WeaponStaticMesh = PrimaryWeaponMesh->GetStaticMesh();
        const bool bIsPlaceholderCube = (WeaponStaticMesh == nullptr)
            || (WeaponStaticMesh == DefaultCubeMesh.Get())
            || WeaponStaticMesh->GetPathName().Contains(TEXT("/Engine/BasicShapes/Cube"));

        FName ResolvedHandSocket = NAME_None;
        if (bHasSkeletalMesh)
        {
            const FName CandidateSockets[] = {
                PrimaryWeaponSocketName,
                TEXT("mixamorig:RightHand"),
                TEXT("RightHand"),
                TEXT("hand_r"),
                TEXT("RightHandIndex1")
            };
            for (const FName Candidate : CandidateSockets)
            {
                if (!Candidate.IsNone() && SkelMesh->DoesSocketExist(Candidate))
                {
                    ResolvedHandSocket = Candidate;
                    break;
                }
            }
        }

        if (!ResolvedHandSocket.IsNone())
        {
            PrimaryWeaponMesh->AttachToComponent(SkelMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, ResolvedHandSocket);
            if (bIsPlaceholderCube)
            {
                PrimaryWeaponMesh->SetRelativeLocation(FVector(0.f, 75.f, 0.f));
                PrimaryWeaponMesh->SetRelativeRotation(FRotator::ZeroRotator);
                PrimaryWeaponMesh->SetRelativeScale3D(FVector(0.08f, 1.9f, 0.14f));
            }
            else
            {
                ApplyWeaponHandleGripOffset(PrimaryWeaponMesh, WeaponHandleGripShiftCm);
            }
        }
        else if (WeaponPivot)
        {
            PrimaryWeaponMesh->AttachToComponent(WeaponPivot, FAttachmentTransformRules::KeepRelativeTransform);
            if (bIsPlaceholderCube)
            {
                PrimaryWeaponMesh->SetRelativeLocation(FVector(75.f, 22.f, 0.f));
                PrimaryWeaponMesh->SetRelativeRotation(FRotator::ZeroRotator);
                PrimaryWeaponMesh->SetRelativeScale3D(FVector(2.1f, 0.08f, 0.14f));
            }
        }
    }

    if (SecondaryWeaponMesh && bHasSkeletalMesh)
    {
        SecondaryWeaponMesh->AttachToComponent(SkelMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SecondaryWeaponSocketName);
    }

    SetSilhouetteColor(BaseSilhouetteColor);
}

void APoyingCharacterBase::ApplyWeaponHandleGripOffset(UStaticMeshComponent* WeaponComp, float ShiftTowardsBladeCm)
{
    if (!WeaponComp || !WeaponComp->GetStaticMesh())
    {
        return;
    }

    WeaponComp->SetRelativeLocation(WeaponHandLocationOffset);
    WeaponComp->SetRelativeRotation(WeaponHandRotationOffset);

    const FBox LocalBounds = WeaponComp->GetStaticMesh()->GetBoundingBox();
    const FVector Extent = LocalBounds.GetExtent();

    FVector LocalLongAxis(0.f, 0.f, 1.f);
    if (Extent.X >= Extent.Y && Extent.X >= Extent.Z)
    {
        LocalLongAxis = FVector(1.f, 0.f, 0.f);
    }
    else if (Extent.Y >= Extent.Z)
    {
        LocalLongAxis = FVector(0.f, 1.f, 0.f);
    }

    const FVector WorldLongAxis = WeaponComp->GetComponentTransform().TransformVectorNoScale(LocalLongAxis).GetSafeNormal();
    if (!WorldLongAxis.IsNearlyZero() && FMath::Abs(ShiftTowardsBladeCm) > KINDA_SMALL_NUMBER)
    {
        WeaponComp->AddWorldOffset(WorldLongAxis * static_cast<double>(ShiftTowardsBladeCm));
    }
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

    if (BaseMat)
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
            if (BodyVisualMesh)
            {
                BodyVisualMesh->SetMaterial(0, BodyVisualMID);
            }
            if (HeadVisualMesh)
            {
                HeadVisualMesh->SetMaterial(0, BodyVisualMID);
            }
            if (ShouldersVisualMesh)
            {
                ShouldersVisualMesh->SetMaterial(0, BodyVisualMID);
            }
        }
    }

    if (HelmetCrestMesh && BaseMat)
    {
        if (!CrestVisualMID)
        {
            CrestVisualMID = UMaterialInstanceDynamic::Create(BaseMat, this);
        }
        if (CrestVisualMID)
        {
            CrestVisualMID->SetVectorParameterValue(TEXT("Color"), PoyingHelmetCrestGoldColor);
            CrestVisualMID->SetVectorParameterValue(TEXT("BaseColor"), PoyingHelmetCrestGoldColor);
            HelmetCrestMesh->SetMaterial(0, CrestVisualMID);
        }
    }

    if (PrimaryWeaponMesh && BaseMat)
    {
        const UStaticMesh* WeaponStaticMesh = PrimaryWeaponMesh->GetStaticMesh();
        const bool bIsPlaceholderCube = (WeaponStaticMesh == nullptr)
            || (WeaponStaticMesh == DefaultCubeMesh.Get())
            || WeaponStaticMesh->GetPathName().Contains(TEXT("/Engine/BasicShapes/Cube"));
        if (bIsPlaceholderCube)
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
}

void APoyingCharacterBase::SetWeaponSwingTransform(float YawOffsetDeg, float PitchOffsetDeg)
{
    if (GetMesh() && GetMesh()->GetSkeletalMeshAsset())
    {
        return;
    }
    if (WeaponPivot)
    {
        WeaponPivot->SetRelativeRotation(FRotator(PitchOffsetDeg, YawOffsetDeg, 0.f));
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
