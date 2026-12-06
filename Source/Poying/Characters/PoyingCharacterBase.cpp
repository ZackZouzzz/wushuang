#include "Characters/PoyingCharacterBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/App.h"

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

    PrimaryWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PrimaryWeaponMesh"));
    PrimaryWeaponMesh->SetupAttachment(GetMesh(), PrimaryWeaponSocketName);
    PrimaryWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    SecondaryWeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SecondaryWeaponMesh"));
    SecondaryWeaponMesh->SetupAttachment(GetMesh(), SecondaryWeaponSocketName);
    SecondaryWeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void APoyingCharacterBase::BeginPlay()
{
    Super::BeginPlay();
    CurrentHP = MaxHP;

    if (PrimaryWeaponMesh && GetMesh())
    {
        PrimaryWeaponMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, PrimaryWeaponSocketName);
    }
    if (SecondaryWeaponMesh && GetMesh())
    {
        SecondaryWeaponMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, SecondaryWeaponSocketName);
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
        if (USkeletalMeshComponent* SkelMesh = GetMesh())
        {
            SkelMesh->SetScalarParameterValueOnMaterials(TEXT("HitFlash"), HitFlashRemainingSeconds > 0.f ? 1.f : 0.f);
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
