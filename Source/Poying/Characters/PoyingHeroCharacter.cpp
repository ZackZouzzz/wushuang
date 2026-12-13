#include "Characters/PoyingHeroCharacter.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/PoyingEnemyCharacter.h"
#include "Combat/PoyingAudioComponent.h"
#include "Combat/PoyingBladeTraceComponent.h"
#include "Combat/PoyingBoonComponent.h"
#include "Combat/PoyingCombatComponent.h"
#include "Combat/PoyingVfxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/PoyingHitFeelConfig.h"
#include "Core/PoyingMoveRules.h"
#include "Data/PoyingWeaponDataAsset.h"
#include "DrawDebugHelpers.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "NavigationInvokerComponent.h"
#include "Platform/PoyingPlatformSubsystem.h"
#include "UI/PoyingHitFeelDebugWidget.h"
#include "UI/PoyingMenuWidgets.h"
#include "UI/PoyingVfxDebugWidget.h"
#include "UObject/ConstructorHelpers.h"
#include "World/PoyingDrillArenaDirector.h"
#include "World/PoyingStageDirector.h"

APoyingHeroCharacter::APoyingHeroCharacter()
{
    MaxHP = 10;
    CurrentHP = MaxHP;

    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->bOrientRotationToMovement = true;
        MoveComp->RotationRate = FRotator(0.f, 720.f, 0.f);
        MoveComp->MaxWalkSpeed = WalkSpeedCm;
        MoveComp->BrakingDecelerationWalking = 2400.f;
        MoveComp->JumpZVelocity = 560.f;
        MoveComp->AirControl = 0.55f;
    }

    CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
    CameraBoom->SetupAttachment(RootComponent);

    HeroNavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("HeroNavInvoker"));
    HeroNavInvoker->SetGenerationRadii(7500.f, 9500.f);
    CameraBoom->TargetArmLength = 540.f;
    CameraBoom->SocketOffset = FVector(0.f, 0.f, 65.f);
    CameraBoom->SetRelativeRotation(FRotator(-17.f, 0.f, 0.f));
    CameraBoom->bUsePawnControlRotation = true;
    CameraBoom->bEnableCameraLag = true;
    CameraBoom->CameraLagSpeed = 12.f;
    CameraBoom->ProbeChannel = ECC_Camera;

    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
    FollowCamera->bUsePawnControlRotation = false;
    FollowCamera->FieldOfView = 75.f;

    BladeTraceComponent = CreateDefaultSubobject<UPoyingBladeTraceComponent>(TEXT("BladeTraceComponent"));
    CombatComponent = CreateDefaultSubobject<UPoyingCombatComponent>(TEXT("CombatComponent"));
    BoonComponent = CreateDefaultSubobject<UPoyingBoonComponent>(TEXT("BoonComponent"));
    AudioComponent = CreateDefaultSubobject<UPoyingAudioComponent>(TEXT("AudioComponent"));
    VfxComponent = CreateDefaultSubobject<UPoyingVfxComponent>(TEXT("VfxComponent"));

    // Procedural Red-Hare / armored warhorse rig (hidden until mounted)
    WarhorseRoot = CreateDefaultSubobject<USceneComponent>(TEXT("WarhorseRoot"));
    WarhorseRoot->SetupAttachment(RootComponent);
    WarhorseRoot->SetRelativeLocation(FVector(0.f, 0.f, WarhorseBaseZ));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> HorseCubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> HorseCylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> HorseSphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

    UStaticMesh* HorseCubeMesh = HorseCubeFinder.Succeeded() ? HorseCubeFinder.Object : nullptr;
    UStaticMesh* HorseCylinderMesh = HorseCylinderFinder.Succeeded() ? HorseCylinderFinder.Object : nullptr;
    UStaticMesh* HorseSphereMesh = HorseSphereFinder.Succeeded() ? HorseSphereFinder.Object : nullptr;

    auto CreateHorsePart = [this](const TCHAR* PartName, UStaticMesh* MeshAsset, const FVector& RelLoc, const FRotator& RelRot, const FVector& RelScale) -> UStaticMeshComponent*
    {
        UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(PartName);
        Part->SetupAttachment(WarhorseRoot);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
        Part->SetRelativeLocation(RelLoc);
        Part->SetRelativeRotation(RelRot);
        Part->SetRelativeScale3D(RelScale);
        if (MeshAsset)
        {
            Part->SetStaticMesh(MeshAsset);
        }
        return Part;
    };

    WarhorseBodyMesh = CreateHorsePart(TEXT("WarhorseBodyMesh"), HorseCubeMesh, FVector(0.f, 0.f, 82.f), FRotator::ZeroRotator, FVector(1.65f, 0.54f, 0.52f));
    WarhorseBardingMesh = CreateHorsePart(TEXT("WarhorseBardingMesh"), HorseCubeMesh, FVector(18.f, 0.f, 85.f), FRotator::ZeroRotator, FVector(1.18f, 0.60f, 0.44f));
    WarhorseSaddleMesh = CreateHorsePart(TEXT("WarhorseSaddleMesh"), HorseCubeMesh, FVector(-6.f, 0.f, 108.f), FRotator::ZeroRotator, FVector(0.52f, 0.48f, 0.14f));
    WarhorseNeckMesh = CreateHorsePart(TEXT("WarhorseNeckMesh"), HorseCubeMesh, FVector(78.f, 0.f, 118.f), FRotator(-32.f, 0.f, 0.f), FVector(0.34f, 0.30f, 0.68f));
    WarhorseHeadMesh = CreateHorsePart(TEXT("WarhorseHeadMesh"), HorseSphereMesh ? HorseSphereMesh : HorseCubeMesh, FVector(106.f, 0.f, 146.f), FRotator(-18.f, 0.f, 0.f), FVector(0.56f, 0.28f, 0.30f));
    WarhorseHeadArmorMesh = CreateHorsePart(TEXT("WarhorseHeadArmorMesh"), HorseCubeMesh, FVector(116.f, 0.f, 152.f), FRotator(-18.f, 0.f, 0.f), FVector(0.38f, 0.28f, 0.14f));
    WarhorseManeMesh = CreateHorsePart(TEXT("WarhorseManeMesh"), HorseCubeMesh, FVector(68.f, 0.f, 130.f), FRotator(-32.f, 0.f, 0.f), FVector(0.14f, 0.10f, 0.72f));
    WarhorseTailMesh = CreateHorsePart(TEXT("WarhorseTailMesh"), HorseCylinderMesh ? HorseCylinderMesh : HorseCubeMesh, FVector(-92.f, 0.f, 74.f), FRotator(28.f, 0.f, 0.f), FVector(0.14f, 0.14f, 0.68f));

    WarhorseLegFLMesh = CreateHorsePart(TEXT("WarhorseLegFLMesh"), HorseCylinderMesh, FVector(58.f, -20.f, 36.f), FRotator::ZeroRotator, FVector(0.16f, 0.16f, 0.72f));
    WarhorseLegFRMesh = CreateHorsePart(TEXT("WarhorseLegFRMesh"), HorseCylinderMesh, FVector(58.f, 20.f, 36.f), FRotator::ZeroRotator, FVector(0.16f, 0.16f, 0.72f));
    WarhorseLegBLMesh = CreateHorsePart(TEXT("WarhorseLegBLMesh"), HorseCylinderMesh, FVector(-58.f, -20.f, 36.f), FRotator::ZeroRotator, FVector(0.16f, 0.16f, 0.72f));
    WarhorseLegBRMesh = CreateHorsePart(TEXT("WarhorseLegBRMesh"), HorseCylinderMesh, FVector(-58.f, 20.f, 36.f), FRotator::ZeroRotator, FVector(0.16f, 0.16f, 0.72f));

    WarhorseRoot->SetVisibility(false, true);
    WarhorseRoot->SetHiddenInGame(true, true);
}

void APoyingHeroCharacter::BeginPlay()
{
    Super::BeginPlay();

    if (const USkeletalMeshComponent* SkelMeshComp = GetMesh())
    {
        CachedSkelMeshBaseZ = static_cast<float>(SkelMeshComp->GetRelativeLocation().Z);
    }
    if (BodyVisualMesh)
    {
        CachedBodyBaseZ = static_cast<float>(BodyVisualMesh->GetRelativeLocation().Z);
    }
    if (HeadVisualMesh)
    {
        CachedHeadBaseZ = static_cast<float>(HeadVisualMesh->GetRelativeLocation().Z);
    }
    if (ShouldersVisualMesh)
    {
        CachedShouldersBaseZ = static_cast<float>(ShouldersVisualMesh->GetRelativeLocation().Z);
    }
    if (HelmetCrestMesh)
    {
        CachedHelmetCrestBaseZ = static_cast<float>(HelmetCrestMesh->GetRelativeLocation().Z);
    }
    if (WeaponPivot)
    {
        CachedWeaponPivotBaseZ = static_cast<float>(WeaponPivot->GetRelativeLocation().Z);
    }
    if (const UCapsuleComponent* Capsule = GetCapsuleComponent())
    {
        WarhorseBaseZ = -Capsule->GetScaledCapsuleHalfHeight();
    }
    if (WarhorseRoot)
    {
        WarhorseRoot->SetRelativeLocation(FVector(0.f, 0.f, WarhorseBaseZ));
        WarhorseRoot->SetVisibility(bIsMounted, true);
        WarhorseRoot->SetHiddenInGame(!bIsMounted, true);
    }
    InitializeWarhorseVisuals();

    if (CameraBoom)
    {
        CameraBoom->TargetArmLength = 540.f;
        CameraBoom->SocketOffset = FVector(0.f, 0.f, 65.f);
        BaseCameraBoomSocketOffset = CameraBoom->SocketOffset;
    }

    if (FollowCamera)
    {
        BaseHeroCameraFov = FollowCamera->FieldOfView;
        BaseCameraFov = FollowCamera->FieldOfView;
        BaseFollowCameraRelRot = FollowCamera->GetRelativeRotation();
    }

    ApplyActiveWeaponSetup();

    if (USkeletalMeshComponent* SkelMesh = GetMesh())
    {
        if (SkelMesh->GetSkeletalMeshAsset() != nullptr && (IdleAnim != nullptr || WalkAnim != nullptr || RunAnim != nullptr))
        {
            SkelMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
            UAnimSequence* StartAnim = IdleAnim ? IdleAnim.Get() : (WalkAnim ? WalkAnim.Get() : RunAnim.Get());
            SkelMesh->PlayAnimation(StartAnim, true);
            ActivePlayedAnim = StartAnim;
            LastAnimMove = EPoyingMoveType::Idle;
            if (!GuandaoMoves.IsEmpty())
            {
                SkelMesh->RegisterOnBoneTransformsFinalizedDelegate(
                    FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &APoyingHeroCharacter::UpdateGuandaoGrip));
            }
        }
    }

    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        if (PC->PlayerCameraManager)
        {
            PC->PlayerCameraManager->ViewPitchMin = MinCameraPitchDeg;
            PC->PlayerCameraManager->ViewPitchMax = MaxCameraPitchDeg;
        }
        FRotator InitialControlRot = PC->GetControlRotation();
        InitialControlRot.Pitch = -17.f;
        InitialControlRot.Roll = 0.f;
        PC->SetControlRotation(InitialControlRot);
        if (CombatMappingContext)
        {
            if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
            {
                Subsystem->AddMappingContext(CombatMappingContext, 0);
            }
        }
    }
}

void APoyingHeroCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (ActiveVfxDebugWidget.IsValid())
    {
        ActiveVfxDebugWidget->RemoveFromParent();
        ActiveVfxDebugWidget.Reset();
    }
    if (HitFeelDebugWidget)
    {
        HitFeelDebugWidget->RemoveFromParent();
        HitFeelDebugWidget = nullptr;
    }
    if (USkeletalMeshComponent* SkelMesh = GetMesh())
    {
        SkelMesh->GlobalAnimRateScale = 1.0f;
    }
    HeroHitStopRemaining = 0.f;
    CameraPunchOffset = FVector::ZeroVector;
    CameraFovKick = 0.f;
    CameraRollKick = 0.f;
    GuandaoFraming = FRotator::ZeroRotator;
    GuandaoFovOffset = 0.f;
    bHasActiveImpactCamera = false;
    ResetAirborneJuggleState();
    if (ExecutionSlowMoRemaining > 0.f)
    {
        ExecutionSlowMoRemaining = 0.f;
        if (UWorld* World = GetWorld())
        {
            UGameplayStatics::SetGlobalTimeDilation(World, 1.f);
        }
        CustomTimeDilation = 1.f;
    }
    if (FollowCamera && FMath::Abs(ExecutionFovOffset) > 0.01f)
    {
        ExecutionFovOffset = 0.f;
        FollowCamera->SetFieldOfView(BaseHeroCameraFov);
    }
    Super::EndPlay(EndPlayReason);
}

void APoyingHeroCharacter::Landed(const FHitResult& Hit)
{
    Super::Landed(Hit);
    const bool bWasAirPlunging = bAirPlungeActive;
    ResetAirborneJuggleState();

    if (bWasAirPlunging)
    {
        bAirPlungeActive = false;
        AirPlungeAnimTimer = 0.28f;
        if (USkeletalMeshComponent* SkelMesh = GetMesh())
        {
            if (SkelMesh->GetSkeletalMeshAsset() != nullptr && SkelMesh->GetAnimationMode() == EAnimationMode::AnimationSingleNode)
            {
                SkelMesh->SetPlayRate(1.15f);
            }
        }
        if (CombatComponent)
        {
            CombatComponent->ExecuteAirPlungeLandingImpact(290.f);
        }
    }
}

void APoyingHeroCharacter::ResetAirborneJuggleState()
{
    const bool bHadAirWeaponPose = (AirWeaponPoseTimer > 0.f);
    bAirPlungeActive = false;
    AirComboStep = 0;
    AirHoverTimer = 0.f;
    AirSlashAnimTimer = 0.f;
    AirWeaponPoseTimer = 0.f;
    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        if (!FMath::IsNearlyEqual(MoveComp->GravityScale, 1.0f))
        {
            MoveComp->GravityScale = 1.0f;
        }
    }
    if (bHadAirWeaponPose && (!CombatComponent || CombatComponent->GetCurrentMove() == EPoyingMoveType::Idle))
    {
        SetWeaponSwingTransform(0.f, 0.f);
    }
}

void APoyingHeroCharacter::UpdateGuandaoFraming(float DeltaSeconds)
{
    // Compose with lock-on and the existing hit kick. An interrupted move eases back
    // to the current player view without restoring a saved camera transform.
    FRotator Framing = FRotator::ZeroRotator;
    float Zoom = 0.f;
    if (CombatComponent && CombatComponent->IsFramedGuandaoMove() && IsAlive()
        && IsLocallyControlled() && FMath::IsNearlyZero(ExecutionFovOffset))
    {
        const bool bMusou = CombatComponent->IsTimedGuandaoMusou();
        const float Scale = FMath::Min(1.f,CombatComponent->GetCameraShakeScale());
        const float T = CombatComponent->GetMoveElapsedSeconds();
        const float Contact = bMusou ? camp::warlordMusouImpactTime :
            .5f*(CombatComponent->GetActivePhaseStartSeconds()+CombatComponent->GetActivePhaseEndSeconds());
        const float D = T - Contact;
        const float Load = FMath::SmoothStep(0.f,bMusou ? .32f : .35f,T)
            * (1-FMath::SmoothStep(-.085f,.065f,D)) * Scale;
        const float Pivot = bMusou ? FMath::SmoothStep(.9f,1.34f,T)*Load : 0.f;
        const float Release = FMath::SmoothStep(-.04f,.07f,D)*(1-FMath::SmoothStep(.08f,.4f,D))*Scale;
        const float Pan = HardLockTarget.IsValid() ? .28f : 1.f;
        Zoom = -(bMusou ? 8.5f : 6.5f)*Load - 3.f*Pivot + (bMusou ? 4.2f : 2.65f)*Release;
        Framing = FRotator((bMusou ? 2.7f : 1.2f)*Load + 1.8f*Release,
            Pan*((bMusou ? -3.8f : -1.7f)*Load + 2.f*Pivot + 1.4f*Release),
            -1.25f*Load - .85f*Pivot + 1.5f*Release);
    }
    else if (GuandaoFovOffset == 0.f && GuandaoFraming.IsZero())
    {
        return;
    }
    const float Weight = 1.f-FMath::Exp(-DeltaSeconds*27.f);
    GuandaoFraming = FMath::Lerp(GuandaoFraming,Framing,Weight);
    GuandaoFovOffset = FMath::Lerp(GuandaoFovOffset,Zoom,Weight);
    if (Framing.IsZero() && GuandaoFraming.IsNearlyZero(.01f) && FMath::Abs(GuandaoFovOffset)<.02f)
    {
        GuandaoFraming = FRotator::ZeroRotator;
        GuandaoFovOffset = 0.f;
    }
}

void APoyingHeroCharacter::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
    Super::CalcCamera(DeltaTime, OutResult);
    if (FollowCamera && FollowCamera->IsActive() && IsLocallyControlled())
    {
        OutResult.FOV += GuandaoFovOffset;
        OutResult.Rotation += GuandaoFraming;
    }
}

void APoyingHeroCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float RealDelta = static_cast<float>(FApp::GetDeltaTime());
    if (HurtInvulnRemaining > 0.f)
    {
        HurtInvulnRemaining = FMath::Max(0.f, HurtInvulnRemaining - DeltaSeconds);
    }
    if (HitReactAnimTimer > 0.f)
    {
        HitReactAnimTimer = FMath::Max(0.f, HitReactAnimTimer - DeltaSeconds);
    }
    if (ValorBuffTimer > 0.f)
    {
        ValorBuffTimer = FMath::Max(0.f, ValorBuffTimer - DeltaSeconds);
    }
    UpdateExecutionCinematic(RealDelta);
    UpdateGuandaoFraming(DeltaSeconds);

    ExecutableScanTimer += RealDelta;
    if (ExecutableScanTimer >= 0.10f)
    {
        ExecutableScanTimer = 0.f;
        RefreshExecutableEnemyCache();
    }

    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        if (PC->WasInputKeyJustPressed(EKeys::F7))
        {
            ToggleHitFeelDebugPanel();
        }
        if (PC->WasInputKeyJustPressed(EKeys::F8))
        {
            ToggleVfxDebugPanel();
        }
        if (PC->WasInputKeyJustPressed(EKeys::M))
        {
            ToggleMount();
        }
        if (PC->WasInputKeyJustPressed(EKeys::F))
        {
            TryExecuteBrokenEnemy();
        }
        if (PC->WasInputKeyJustPressed(EKeys::C))
        {
            if (bIsMounted)
            {
                SetMounted(false);
            }
            AttackFollowThroughTimer = 0.f;
            if (CombatComponent)
            {
                CombatComponent->TriggerLauncherUppercut();
            }
        }
        if (PC->WasInputKeyJustPressed(EKeys::SpaceBar))
        {
            HandleJump();
        }
        if (PC->WasInputKeyJustPressed(EKeys::CapsLock))
        {
            bSprintToggled = !bSprintToggled;
        }

        const bool bShiftHeld = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
        if (bShiftHeld)
        {
            ShiftHoldDuration += DeltaSeconds;
        }
        else if (ShiftHoldDuration > 0.f)
        {
            if (ShiftHoldDuration < 0.22f)
            {
                HandleDodge();
            }
            ShiftHoldDuration = 0.f;
        }

        const bool bHasMovement = (GetVelocity().Size2D() > 25.f || !GetPendingMovementInputVector().IsNearlyZero());
        const bool bNewSprinting = !bIsMounted && (bSprintToggled || (ShiftHoldDuration >= 0.14f && bShiftHeld)) && bHasMovement;
        if (bNewSprinting != bIsSprinting)
        {
            bIsSprinting = bNewSprinting;
            RefreshMovementSpeed();
        }
    }
    if (!IsAlive())
    {
        bIsSprinting = false;
        ShiftHoldDuration = 0.f;
        ResetAirborneJuggleState();
        if (bIsMounted)
        {
            SetMounted(false);
        }
    }
    else if (UCharacterMovementComponent* AirMoveComp = GetCharacterMovement())
    {
        if (AirMoveComp->IsFalling())
        {
            if (AirHoverTimer > 0.f)
            {
                AirHoverTimer = FMath::Max(0.f, AirHoverTimer - DeltaSeconds);
                if (AirHoverTimer <= 0.f && AirPlungeAnimTimer <= 0.f && !bAirPlungeActive)
                {
                    AirMoveComp->GravityScale = 1.0f;
                }
            }
            if (AirWeaponPoseTimer > 0.f)
            {
                AirWeaponPoseTimer = FMath::Max(0.f, AirWeaponPoseTimer - DeltaSeconds);
                if (!CombatComponent || CombatComponent->GetCurrentMove() == EPoyingMoveType::Idle)
                {
                    if (AirWeaponPoseTimer <= 0.f)
                    {
                        SetWeaponSwingTransform(0.f, 0.f);
                    }
                    else
                    {
                        const float Alpha = 1.f - FMath::Clamp(AirWeaponPoseTimer / 0.20f, 0.f, 1.f);
                        const float StartYaw = (AirComboStep == 2) ? 75.f : -75.f;
                        const float EndYaw = (AirComboStep == 2) ? -75.f : 75.f;
                        const float PitchDeg = (AirComboStep == 3) ? FMath::Lerp(-16.f, 18.f, Alpha) : -6.f;
                        SetWeaponSwingTransform(FMath::Lerp(StartYaw, EndYaw, Alpha), PitchDeg);
                    }
                }
            }
        }
        else if (!bAirPlungeActive && (AirComboStep != 0 || AirHoverTimer > 0.f || AirSlashAnimTimer > 0.f || !FMath::IsNearlyEqual(AirMoveComp->GravityScale, 1.0f)))
        {
            ResetAirborneJuggleState();
        }
    }

    UpdateMountedCavalry(DeltaSeconds);
    UpdateTrampleCameraShake(DeltaSeconds);
    const int32 AuraTier = CombatComponent ? CombatComponent->GetCurrentAuraTier() : 0;
    const bool bFever = CombatComponent && CombatComponent->IsComboFeverActive();
    const int32 GuandaoTier = WeaponStyle == EPoyingWeaponStyle::Guandao && IsAlive()
        ? FMath::Max(AuraTier, bFever ? 3 : 0) : 0;
    const bool bCustomAura = VfxComponent && VfxComponent->UpdateGuandaoAura(GuandaoTier);
    if (!bCustomAura && CombatComponent && (AuraTier >= 2 || bFever))
    {
        FeverAuraDrawTimer += DeltaSeconds;
        if (FeverAuraDrawTimer >= 0.06f)
        {
            FeverAuraDrawTimer = 0.f;
            if (UWorld* World = GetWorld())
            {
                const float TimeSec = static_cast<float>(World->GetTimeSeconds());
                const float Pulse = 0.5f + 0.5f * FMath::Sin(TimeSec * 6.5f);
                const float OuterRadius = FMath::Lerp(68.f, 82.f, Pulse);
                const float InnerRadius = FMath::Lerp(46.f, 54.f, 1.f - Pulse);
                const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.f;
                const FVector FeetCenter = GetActorLocation() - FVector(0.f, 0.f, HalfHeight - 6.f);

                const float SwirlAngle = TimeSec * 4.2f;
                const FVector AxisX(FMath::Cos(SwirlAngle), FMath::Sin(SwirlAngle), 0.f);
                const FVector AxisY(-FMath::Sin(SwirlAngle), FMath::Cos(SwirlAngle), 0.f);

                FColor OuterAuraColor(220, 40, 35);
                FColor InnerAuraColor(255, 200, 55);
                if (AuraTier >= 4)
                {
                    OuterAuraColor = FColor(195, 75, 255);
                    InnerAuraColor = FColor(255, 228, 110);
                }
                else if (AuraTier == 2 && !CombatComponent->IsComboFeverActive())
                {
                    OuterAuraColor = FColor(75, 228, 255);
                    InnerAuraColor = FColor(255, 215, 90);
                }

                DrawDebugCircle(World, FeetCenter, OuterRadius, 24, OuterAuraColor, false, 0.08f, 0, 2.5f, AxisX, AxisY, false);
                DrawDebugCircle(World, FeetCenter + FVector(0.f, 0.f, 4.f), InnerRadius, 12, InnerAuraColor, false, 0.08f, 0, 1.8f, AxisX, AxisY, false);
            }
        }
    }
    else
    {
        FeverAuraDrawTimer = 0.06f;
    }
    UpdateHardLockCamera(DeltaSeconds);
    UpdateCharacterAnimation(DeltaSeconds);

    // 3-Phase Animation PlayRate Curve & Selective Attacker HitStop
    {
        const FPoyingHitFeelTuning Tuning = CombatComponent ? CombatComponent->GetHitFeelTuning() : FPoyingHitFeelTuning{};
        if (USkeletalMeshComponent* SkelMesh = GetMesh())
        {
            const UCharacterMovementComponent* MoveComp = GetCharacterMovement();
            const bool bInJumpCleaveSlowMo = bAirPlungeActive && (MoveComp != nullptr && MoveComp->IsFalling());

            if (HeroHitStopRemaining > 0.f)
            {
                HeroHitStopRemaining = FMath::Max(0.f, HeroHitStopRemaining - RealDelta);
            }

            if (HeroHitStopRemaining > 0.f)
            {
                SkelMesh->GlobalAnimRateScale = Tuning.HitStopAnimRate;
            }
            else if (!bInJumpCleaveSlowMo)
            {
                float CurveAlpha = 0.f;
                bool bCurveHeavy = false;
                if (CombatComponent && CombatComponent->GetCurrentAttackCurveProgress(CurveAlpha, bCurveHeavy))
                {
                    // Auto-fit long 3-4s Meshy single-slash clips so the entire wind-up -> sweep -> follow-through
                    // completes cleanly inside the single-attack window instead of cutting off at ~20%.
                    float ClipFitScale = 1.0f;
                    if (const UAnimSequence* ActiveAnim = ActivePlayedAnim.Get())
                    {
                        const float ClipLen = ActiveAnim->GetPlayLength();
                        if (ClipLen > 1.25f)
                        {
                            const float TargetMoveDur = bCurveHeavy ? 0.90f : 0.72f;
                            ClipFitScale = FMath::Clamp((ClipLen * 0.76f) / TargetMoveDur, 1.40f, 3.60f);
                        }
                    }
                    SkelMesh->GlobalAnimRateScale = PoyingEvaluateAttackPlayRate(Tuning, CurveAlpha, bCurveHeavy) * ClipFitScale;
                }
                else if (!FMath::IsNearlyEqual(SkelMesh->GlobalAnimRateScale, 1.0f))
                {
                    SkelMesh->GlobalAnimRateScale = 1.0f;
                }
            }
        }

        // Directional Spring-Damped Camera Punch + Dynamic FOV Snap + Micro Roll Kick
        if (bHasActiveImpactCamera)
        {
            const float RecoveryRate = FMath::Max(1.f, Tuning.CameraSpringRecoveryRate);
            CameraPunchOffset = FMath::VInterpTo(CameraPunchOffset, FVector::ZeroVector, RealDelta, RecoveryRate);
            CameraFovKick = FMath::FInterpTo(CameraFovKick, 0.f, RealDelta, RecoveryRate);
            CameraRollKick = FMath::FInterpTo(CameraRollKick, 0.f, RealDelta, RecoveryRate);

            if (CameraPunchOffset.IsNearlyZero(0.05f))
            {
                CameraPunchOffset = FVector::ZeroVector;
            }
            if (FMath::Abs(CameraFovKick) <= 0.02f)
            {
                CameraFovKick = 0.f;
            }
            if (FMath::Abs(CameraRollKick) <= 0.01f)
            {
                CameraRollKick = 0.f;
            }

            if (CameraBoom)
            {
                CameraBoom->SocketOffset = BaseCameraBoomSocketOffset + CameraPunchOffset;
            }
            if (FollowCamera)
            {
                FollowCamera->SetFieldOfView(BaseCameraFov + CameraFovKick + ExecutionFovOffset);
                FRotator CamRot = BaseFollowCameraRelRot;
                CamRot.Roll += CameraRollKick;
                FollowCamera->SetRelativeRotation(CamRot);
            }

            if (CameraPunchOffset.IsZero() && FMath::IsNearlyZero(CameraFovKick) && FMath::IsNearlyZero(CameraRollKick))
            {
                bHasActiveImpactCamera = false;
            }
        }
    }
}

void APoyingHeroCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);

    if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent))
    {
        if (MoveAction)
        {
            EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &APoyingHeroCharacter::HandleMove);
        }
        if (LookAction)
        {
            EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &APoyingHeroCharacter::HandleLook);
        }
        if (LightAttackAction)
        {
            EnhancedInput->BindAction(LightAttackAction, ETriggerEvent::Started, this, &APoyingHeroCharacter::HandleLightAttack);
        }
        if (HeavyAttackAction)
        {
            EnhancedInput->BindAction(HeavyAttackAction, ETriggerEvent::Started, this, &APoyingHeroCharacter::HandleHeavyAttack);
        }
        if (DodgeAction)
        {
            EnhancedInput->BindAction(DodgeAction, ETriggerEvent::Started, this, &APoyingHeroCharacter::HandleDodge);
        }
        if (GuardAction)
        {
            EnhancedInput->BindAction(GuardAction, ETriggerEvent::Started, this, &APoyingHeroCharacter::HandleGuard);
        }
        if (MusouAction)
        {
            EnhancedInput->BindAction(MusouAction, ETriggerEvent::Started, this, &APoyingHeroCharacter::HandleMusou);
        }
        if (ToggleLockAction)
        {
            EnhancedInput->BindAction(ToggleLockAction, ETriggerEvent::Started, this, &APoyingHeroCharacter::ToggleHardLockOn);
        }
        if (ToggleWeaponStyleAction)
        {
            EnhancedInput->BindAction(ToggleWeaponStyleAction, ETriggerEvent::Started, this, &APoyingHeroCharacter::ToggleWeaponStyle);
        }
        if (ToggleDebugBladeAction)
        {
            EnhancedInput->BindAction(ToggleDebugBladeAction, ETriggerEvent::Started, this, &APoyingHeroCharacter::HandleToggleDebugBlade);
        }
        if (ResetDrillAction)
        {
            EnhancedInput->BindAction(ResetDrillAction, ETriggerEvent::Started, this, &APoyingHeroCharacter::HandleResetDrill);
        }
        if (ToggleDrillPresetAction)
        {
            EnhancedInput->BindAction(ToggleDrillPresetAction, ETriggerEvent::Started, this, &APoyingHeroCharacter::HandleToggleDrillPreset);
        }
        if (PauseAction)
        {
            EnhancedInput->BindAction(PauseAction, ETriggerEvent::Started, this, &APoyingHeroCharacter::HandleTogglePause);
        }
    }
}

void APoyingHeroCharacter::HandleMove(const FInputActionValue& Value)
{
    const FVector2D Axis = Value.Get<FVector2D>();
    if (!Controller || Axis.IsNearlyZero())
    {
        return;
    }

    const FRotator ControlYaw(0.f, Controller->GetControlRotation().Yaw, 0.f);
    const FVector ForwardDir = FRotationMatrix(ControlYaw).GetUnitAxis(EAxis::X);
    const FVector RightDir = FRotationMatrix(ControlYaw).GetUnitAxis(EAxis::Y);

    AddMovementInput(ForwardDir, Axis.Y);
    AddMovementInput(RightDir, Axis.X);
}

void APoyingHeroCharacter::HandleLook(const FInputActionValue& Value)
{
    if (HardLockTarget.IsValid())
    {
        return;
    }
    const FVector2D Axis = Value.Get<FVector2D>();
    AddControllerYawInput(Axis.X);
    AddControllerPitchInput(Axis.Y);
}

void APoyingHeroCharacter::HandleLightAttack()
{
    const UCharacterMovementComponent* MoveComp = GetCharacterMovement();
    if (MoveComp && MoveComp->IsFalling())
    {
        PerformMidAirHoverSlash();
        return;
    }
    AttackFollowThroughTimer = 0.f;
    if (CombatComponent) CombatComponent->QueueCombatInput(EPoyingCombatInput::Light);
}

void APoyingHeroCharacter::HandleHeavyAttack()
{
    const UCharacterMovementComponent* MoveComp = GetCharacterMovement();
    if (MoveComp && MoveComp->IsFalling())
    {
        TriggerAirborneJumpCleave();
        return;
    }
    AttackFollowThroughTimer = 0.f;
    if (CombatComponent) CombatComponent->QueueCombatInput(EPoyingCombatInput::Heavy);
}

void APoyingHeroCharacter::PerformMidAirHoverSlash()
{
    if (!IsAlive() || AirComboStep >= 3)
    {
        return;
    }

    UCharacterMovementComponent* MoveComp = GetCharacterMovement();
    if (!MoveComp || !MoveComp->IsFalling())
    {
        return;
    }

    ++AirComboStep;
    AttackFollowThroughTimer = 0.f;
    AirPlungeAnimTimer = 0.f;
    AirHoverTimer = 0.26f;
    AirSlashAnimTimer = 0.28f;
    AirWeaponPoseTimer = 0.20f;

    MoveComp->GravityScale = 0.22f;
    if (MoveComp->Velocity.Z < 65.0)
    {
        MoveComp->Velocity.Z = 65.0;
    }

    AActor* AirSnapTarget = GetHardLockTarget();
    if (!AirSnapTarget)
    {
        AirSnapTarget = FindSoftLockTarget(420.f, 70.f);
    }
    if (AirSnapTarget)
    {
        const FVector ToTarget2D = (AirSnapTarget->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
        if (!ToTarget2D.IsNearlyZero())
        {
            SetActorRotation(ToTarget2D.Rotation());
        }
    }

    UAnimSequence* AirSlashAnim = nullptr;
    if (AirComboStep == 1)
    {
        AirSlashAnim = LightAttackAnim ? LightAttackAnim.Get() : HeavyAttackAnim.Get();
    }
    else if (AirComboStep == 2)
    {
        AirSlashAnim = LightAttackAnim2 ? LightAttackAnim2.Get()
            : (LightAttackAnim ? LightAttackAnim.Get() : HeavyAttackAnim.Get());
    }
    else
    {
        AirSlashAnim = JumpAttackAnim ? JumpAttackAnim.Get()
            : (LightAttackAnim3 ? LightAttackAnim3.Get() : HeavyAttackAnim.Get());
    }

    if (AirSlashAnim && (WeaponStyle != EPoyingWeaponStyle::Guandao || !GuandaoAirCombo.IsValidIndex(AirComboStep - 1)))
    {
        LastCombatAnim = AirSlashAnim;
        if (USkeletalMeshComponent* SkelMesh = GetMesh())
        {
            if (SkelMesh->GetSkeletalMeshAsset() != nullptr && SkelMesh->GetAnimationMode() == EAnimationMode::AnimationSingleNode)
            {
                SkelMesh->PlayAnimation(AirSlashAnim, false);
                SkelMesh->SetPlayRate(1.30f);
                ActivePlayedAnim = AirSlashAnim;
            }
        }
    }

    if (CombatComponent)
    {
        CombatComponent->ExecuteMidAirHoverSlashSweep(AirComboStep, 270.f);
    }
}

void APoyingHeroCharacter::TriggerAirborneJumpCleave()
{
    const bool bWasAlreadyPlunging = bAirPlungeActive;
    bAirPlungeActive = true;
    AirPlungeAnimTimer = 1.25f;
    AttackFollowThroughTimer = 0.f;
    AirHoverTimer = 0.f;
    AirSlashAnimTimer = 0.f;
    AirWeaponPoseTimer = 0.f;
    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->GravityScale = 1.6f;
    }
    if (!bWasAlreadyPlunging)
    {
        FVector Forward = GetActorForwardVector().GetSafeNormal2D();
        if (Forward.IsNearlyZero())
        {
            Forward = FVector::ForwardVector;
        }
        LaunchCharacter(Forward * 260.f + FVector(0.f, 0.f, -920.f), false, true);

        if (USkeletalMeshComponent* SkelMesh = GetMesh())
        {
            if (SkelMesh->GetSkeletalMeshAsset() != nullptr && SkelMesh->GetAnimationMode() == EAnimationMode::AnimationSingleNode)
            {
                UAnimSequence* PlungeAnim = JumpAttackAnim ? JumpAttackAnim.Get()
                    : (HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get());
                if (PlungeAnim && (WeaponStyle != EPoyingWeaponStyle::Guandao || !GuandaoMoves.Contains(EPoyingMoveType::AirSlam)))
                {
                    SkelMesh->PlayAnimation(PlungeAnim, false);
                    SkelMesh->SetPlayRate(0.52f);
                    ActivePlayedAnim = PlungeAnim;
                }
            }
        }
    }
    if (CombatComponent)
    {
        CombatComponent->QueueCombatInput(EPoyingCombatInput::Heavy);
    }
}

void APoyingHeroCharacter::HandleJump()
{
    if (LastJumpHandledFrame == GFrameCounter || !IsAlive())
    {
        return;
    }
    LastJumpHandledFrame = GFrameCounter;

    if (bIsMounted)
    {
        SetMounted(false);
    }

    UCharacterMovementComponent* MoveComp = GetCharacterMovement();
    if (!MoveComp || MoveComp->IsFalling())
    {
        return;
    }

    AttackFollowThroughTimer = 0.f;
    AirPlungeAnimTimer = 0.f;
    bAirPlungeActive = false;

    if (CombatComponent && CombatComponent->IsLaunchFollowWindowOpen() && CombatComponent->TryTriggerLaunchChaseJump())
    {
        ResetAirborneJuggleState();
        if (USkeletalMeshComponent* SkelMesh = GetMesh())
        {
            if (SkelMesh->GetSkeletalMeshAsset() != nullptr && SkelMesh->GetAnimationMode() == EAnimationMode::AnimationSingleNode)
            {
                UAnimSequence* LeapAnim = JumpAttackAnim ? JumpAttackAnim.Get()
                    : (DodgeAnim ? DodgeAnim.Get() : RunAnim.Get());
                if (LeapAnim)
                {
                    SkelMesh->PlayAnimation(LeapAnim, false);
                    SkelMesh->SetPlayRate(1.15f);
                    ActivePlayedAnim = LeapAnim;
                }
            }
        }
        return;
    }

    if (CombatComponent &&
        CombatComponent->GetCurrentMove() != EPoyingMoveType::Idle &&
        CombatComponent->GetCurrentMove() != EPoyingMoveType::Musou)
    {
        if (USkeletalMeshComponent* SkelMesh = GetMesh())
        {
            if (UAnimInstance* AnimInst = SkelMesh->GetAnimInstance())
            {
                AnimInst->Montage_Stop(0.05f);
            }
        }
        CombatComponent->OnMoveMontageEnded();
    }

    ResetAirborneJuggleState();
    LaunchCharacter(FVector(0.f, 0.f, 540.f), false, true);
}

void APoyingHeroCharacter::HandleDodge()
{
    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        if (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift))
        {
            return;
        }
        if (PC->IsInputKeyDown(EKeys::SpaceBar))
        {
            HandleJump();
            return;
        }
    }

    if (LastDodgeHandledFrame == GFrameCounter || !IsAlive())
    {
        return;
    }
    LastDodgeHandledFrame = GFrameCounter;

    AttackFollowThroughTimer = 0.f;
    AirPlungeAnimTimer = 0.f;
    bAirPlungeActive = false;
    if (CombatComponent) CombatComponent->QueueCombatInput(EPoyingCombatInput::Dodge);
}

void APoyingHeroCharacter::HandleGuard()
{
    if (CombatComponent) CombatComponent->QueueCombatInput(EPoyingCombatInput::Guard);
}

void APoyingHeroCharacter::HandleMusou()
{
    if (CombatComponent) CombatComponent->QueueCombatInput(EPoyingCombatInput::Musou);
}

void APoyingHeroCharacter::HandleToggleDebugBlade()
{
    if (BladeTraceComponent) BladeTraceComponent->ToggleDebugArc();
}

void APoyingHeroCharacter::HandleResetDrill()
{
    if (APoyingDrillArenaDirector* Director = Cast<APoyingDrillArenaDirector>(UGameplayStatics::GetActorOfClass(this, APoyingDrillArenaDirector::StaticClass())))
    {
        Director->ResetArena();
    }
    else if (APoyingStageDirector* StageDirector = Cast<APoyingStageDirector>(UGameplayStatics::GetActorOfClass(this, APoyingStageDirector::StaticClass())))
    {
        StageDirector->RetryCurrentStage();
    }
}

void APoyingHeroCharacter::HandleToggleDrillPreset()
{
    if (APoyingDrillArenaDirector* Director = Cast<APoyingDrillArenaDirector>(UGameplayStatics::GetActorOfClass(this, APoyingDrillArenaDirector::StaticClass())))
    {
        Director->ToggleDrillPreset();
    }
}

void APoyingHeroCharacter::HandleTogglePause()
{
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC)
    {
        return;
    }

    const bool bPaused = UGameplayStatics::IsGamePaused(this);
    const bool bNewPaused = !bPaused;
    UGameplayStatics::SetGamePaused(this, bNewPaused);

    if (bNewPaused)
    {
        if (ActivePauseWidget.IsValid() && !ActivePauseWidget->IsInViewport())
        {
            ActivePauseWidget.Reset();
        }
        if (!ActivePauseWidget.IsValid())
        {
            if (UPoyingPauseSettingsWidget* PauseWidget = CreateWidget<UPoyingPauseSettingsWidget>(PC, UPoyingPauseSettingsWidget::StaticClass()))
            {
                PauseWidget->AddToViewport(100);
                ActivePauseWidget = PauseWidget;
            }
        }
        PC->bShowMouseCursor = true;
        FInputModeGameAndUI InputMode;
        InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        InputMode.SetHideCursorDuringCapture(false);
        PC->SetInputMode(InputMode);
    }
    else
    {
        if (ActivePauseWidget.IsValid())
        {
            ActivePauseWidget->RemoveFromParent();
            ActivePauseWidget.Reset();
        }
        const bool bVfxPanelOpen = ActiveVfxDebugWidget.IsValid() && ActiveVfxDebugWidget->IsInViewport();
        const bool bHitFeelPanelOpen = (HitFeelDebugWidget != nullptr && HitFeelDebugWidget->IsInViewport());
        if (!bVfxPanelOpen && !bHitFeelPanelOpen)
        {
            PC->bShowMouseCursor = false;
            const FInputModeGameOnly InputMode;
            PC->SetInputMode(InputMode);
        }
    }
}

void APoyingHeroCharacter::ToggleVfxDebugPanel()
{
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC)
    {
        return;
    }

    if (ActiveVfxDebugWidget.IsValid() && ActiveVfxDebugWidget->IsInViewport())
    {
        ActiveVfxDebugWidget->RemoveFromParent();
        ActiveVfxDebugWidget.Reset();

        const bool bHitFeelPanelOpen = (HitFeelDebugWidget != nullptr && HitFeelDebugWidget->IsInViewport());
        if (!UGameplayStatics::IsGamePaused(this) && !bHitFeelPanelOpen)
        {
            PC->bShowMouseCursor = false;
            const FInputModeGameOnly InputMode;
            PC->SetInputMode(InputMode);
        }
        return;
    }

    ActiveVfxDebugWidget.Reset();
    if (UPoyingVfxDebugWidget* DebugWidget = CreateWidget<UPoyingVfxDebugWidget>(PC, UPoyingVfxDebugWidget::StaticClass()))
    {
        DebugWidget->BindTargetVfxComponent(VfxComponent.Get());
        DebugWidget->AddToViewport(80);
        ActiveVfxDebugWidget = DebugWidget;

        PC->bShowMouseCursor = true;
        FInputModeGameAndUI InputMode;
        InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        InputMode.SetHideCursorDuringCapture(false);
        PC->SetInputMode(InputMode);
    }
}

void APoyingHeroCharacter::ToggleHitFeelDebugPanel()
{
    APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC)
    {
        return;
    }

    if (HitFeelDebugWidget && HitFeelDebugWidget->IsInViewport())
    {
        HitFeelDebugWidget->RemoveFromParent();
        HitFeelDebugWidget = nullptr;

        const bool bVfxPanelOpen = ActiveVfxDebugWidget.IsValid() && ActiveVfxDebugWidget->IsInViewport();
        if (!UGameplayStatics::IsGamePaused(this) && !bVfxPanelOpen)
        {
            PC->bShowMouseCursor = false;
            const FInputModeGameOnly InputMode;
            PC->SetInputMode(InputMode);
        }
        return;
    }

    HitFeelDebugWidget = nullptr;
    if (UPoyingHitFeelDebugWidget* DebugWidget = CreateWidget<UPoyingHitFeelDebugWidget>(PC, UPoyingHitFeelDebugWidget::StaticClass()))
    {
        DebugWidget->BindTargetCombatComponent(CombatComponent.Get());
        DebugWidget->AddToViewport(82);
        HitFeelDebugWidget = DebugWidget;

        PC->bShowMouseCursor = true;
        FInputModeGameAndUI InputMode;
        InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        InputMode.SetHideCursorDuringCapture(false);
        PC->SetInputMode(InputMode);
    }
}

void APoyingHeroCharacter::TriggerSelectiveHitStop(float DurationSeconds)
{
    if (DurationSeconds <= 0.f)
    {
        return;
    }

    HeroHitStopRemaining = FMath::Max(HeroHitStopRemaining, DurationSeconds);
    if (USkeletalMeshComponent* SkelMesh = GetMesh())
    {
        const float Rate = CombatComponent ? CombatComponent->GetHitFeelTuning().HitStopAnimRate : 0.02f;
        SkelMesh->GlobalAnimRateScale = Rate;
    }
}

void APoyingHeroCharacter::TriggerDirectionalImpactCamera(const FVector& SlashDir, bool bHeavy, bool bMusou, float ComboSign)
{
    const FPoyingHitFeelTuning Tuning = CombatComponent ? CombatComponent->GetHitFeelTuning() : FPoyingHitFeelTuning{};
    const float WeightScale = bMusou ? 1.45f : (bHeavy ? 1.15f : 0.72f);
    const float Sign = (ComboSign >= 0.f) ? 1.f : -1.f;

    FVector LocalSlashDir = FVector::RightVector * Sign;
    if (!SlashDir.IsNearlyZero())
    {
        if (CameraBoom)
        {
            LocalSlashDir = CameraBoom->GetComponentTransform().InverseTransformVectorNoScale(SlashDir).GetSafeNormal();
        }
        else
        {
            LocalSlashDir = GetActorTransform().InverseTransformVectorNoScale(SlashDir).GetSafeNormal();
        }
        if (LocalSlashDir.IsNearlyZero())
        {
            LocalSlashDir = FVector::RightVector * Sign;
        }
    }

    // Multi-target hits can reverse the impact sign on consecutive ticks.
    // Let the move own the large camera motion and retain a small contact cue.
    const float KickScale = CombatComponent && CombatComponent->IsFramedGuandaoMove()
        ? .21f * CombatComponent->GetCameraShakeScale() : 1.f;
    const float PunchDist = Tuning.CameraPunchDistanceCm * WeightScale * FMath::Sqrt(KickScale);
    CameraPunchOffset = FVector(
        -PunchDist * 0.35f + LocalSlashDir.X * PunchDist * 0.45f,
        LocalSlashDir.Y * PunchDist,
        (bHeavy || bMusou) ? -PunchDist * 0.25f : -PunchDist * 0.10f);

    const float FovPunch = bMusou
        ? Tuning.MusouFovPunchDeg
        : (bHeavy ? Tuning.HeavyFovPunchDeg : Tuning.LightFovPunchDeg);
    CameraFovKick = FMath::Max(CameraFovKick, FovPunch * KickScale);
    CameraRollKick = Tuning.CameraRollKickDeg * WeightScale * Sign * KickScale;
    bHasActiveImpactCamera = true;

    if (CameraBoom)
    {
        CameraBoom->SocketOffset = BaseCameraBoomSocketOffset + CameraPunchOffset;
    }
    if (FollowCamera)
    {
        FollowCamera->SetFieldOfView(BaseCameraFov + CameraFovKick + ExecutionFovOffset);
        FRotator CamRot = BaseFollowCameraRelRot;
        CamRot.Roll += CameraRollKick;
        FollowCamera->SetRelativeRotation(CamRot);
    }
}

void APoyingHeroCharacter::ToggleWeaponStyle()
{
    if (!IsAlive())
    {
        return;
    }

    const bool bShouldTriggerSwitchCancel = CombatComponent &&
        (CombatComponent->GetCurrentMove() != EPoyingMoveType::Idle ||
         AttackFollowThroughTimer > 0.f ||
         CombatComponent->IsBladePulseWindowOpen());

    WeaponStyle = (WeaponStyle == EPoyingWeaponStyle::Guandao)
        ? EPoyingWeaponStyle::TwinHalberd
        : EPoyingWeaponStyle::Guandao;
    ApplyActiveWeaponSetup();

    if (bShouldTriggerSwitchCancel && CombatComponent)
    {
        if (CombatComponent->TriggerSwitchCancelAttack())
        {
            AttackFollowThroughTimer = 0.32f;
            if (USkeletalMeshComponent* SkelMesh = GetMesh())
            {
                if (SkelMesh->GetSkeletalMeshAsset() != nullptr && SkelMesh->GetAnimationMode() == EAnimationMode::AnimationSingleNode)
                {
                    UAnimSequence* SwitchSpinAnim = GuardBreakAnim ? GuardBreakAnim.Get()
                        : (LightAttackAnim3 ? LightAttackAnim3.Get()
                            : (HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get()));
                    if (SwitchSpinAnim && (WeaponStyle != EPoyingWeaponStyle::Guandao || !GuandaoMoves.Contains(EPoyingMoveType::Whirl)))
                    {
                        LastCombatAnim = SwitchSpinAnim;
                        SkelMesh->PlayAnimation(SwitchSpinAnim, false);
                        SkelMesh->SetPlayRate(1.38f);
                        ActivePlayedAnim = SwitchSpinAnim;
                    }
                }
            }
        }
    }
}

void APoyingHeroCharacter::ApplyActiveWeaponSetup()
{
    RestoreGuandaoGrip();
    UPoyingWeaponDataAsset* ActiveData = (WeaponStyle == EPoyingWeaponStyle::TwinHalberd)
        ? TwinHalberdWeaponData.Get()
        : GuandaoWeaponData.Get();

    if (ActiveData)
    {
        BaseMoveSpeedCm = ActiveData->MoveSpeedCm;
    }
    else
    {
        BaseMoveSpeedCm = (WeaponStyle == EPoyingWeaponStyle::TwinHalberd)
            ? TwinHalberdMoveSpeedCm
            : GuandaoMoveSpeedCm;
    }
    RefreshMovementSpeed();

    if (ActiveData)
    {
        if (PrimaryWeaponMesh && ActiveData->PrimaryMesh)
        {
            PrimaryWeaponMesh->SetStaticMesh(ActiveData->PrimaryMesh);
            const bool bIsPlaceholderCube = (ActiveData->PrimaryMesh == DefaultCubeMesh.Get())
                || ActiveData->PrimaryMesh->GetPathName().Contains(TEXT("/Engine/BasicShapes/Cube"));
            if (!bIsPlaceholderCube)
            {
                PrimaryWeaponMesh->EmptyOverrideMaterials();
                const FVector CurScale = PrimaryWeaponMesh->GetRelativeScale3D();
                if (CurScale.Equals(FVector(0.08f, 1.9f, 0.14f), 0.01f) || CurScale.Equals(FVector(2.1f, 0.08f, 0.14f), 0.01f))
                {
                    PrimaryWeaponMesh->SetRelativeScale3D(FVector::OneVector);
                }
                ApplyWeaponHandleGripOffset(PrimaryWeaponMesh, WeaponHandleGripShiftCm);
            }
        }
        if (SecondaryWeaponMesh)
        {
            SecondaryWeaponMesh->SetStaticMesh(ActiveData->SecondaryMesh);
        }
        if (BladeTraceComponent)
        {
            BladeTraceComponent->ConfigureWeaponMesh(PrimaryWeaponMesh, ActiveData->BladeRootSocket, ActiveData->BladeMidSocket, ActiveData->BladeTipSocket);
        }
    }
    else if (BladeTraceComponent)
    {
        BladeTraceComponent->ConfigureWeaponMesh(PrimaryWeaponMesh);
    }

    if (PrimaryWeaponMesh)
    {
        PrimaryWeaponMesh->SetVisibility(true);
        PrimaryWeaponMesh->SetHiddenInGame(false);
    }

    if (CombatComponent)
    {
        CombatComponent->SetActiveWeaponData(ActiveData);
    }
}

void APoyingHeroCharacter::RestoreGuandaoGrip()
{
    if (PreGuandaoWeaponTransform.IsSet() && PrimaryWeaponMesh)
    {
        PrimaryWeaponMesh->SetRelativeTransform(PreGuandaoWeaponTransform.GetValue());
        PreGuandaoWeaponTransform.Reset();
    }
}

void APoyingHeroCharacter::UpdateGuandaoGrip()
{
    // Use the evaluated pose so the prop and hands stay on the same frame.
    if (WeaponStyle != EPoyingWeaponStyle::Guandao || !bUseGuandaoGrip
        || !PrimaryWeaponMesh || !PrimaryWeaponMesh->GetStaticMesh())
    {
        RestoreGuandaoGrip();
        return;
    }

    const USkeletalMeshComponent* MeshComp = GetMesh();
    const FVector Left = FMath::Lerp(MeshComp->GetSocketLocation(TEXT("LeftHand")),
        MeshComp->GetSocketLocation(TEXT("LeftHandMiddle1")), 0.75);
    const FVector Right = FMath::Lerp(MeshComp->GetSocketLocation(TEXT("RightHand")),
        MeshComp->GetSocketLocation(TEXT("RightHandMiddle1")), 0.75);
    const FVector Axis = (Left - Right).GetSafeNormal();
    if (Axis.IsNearlyZero())
    {
        return;
    }
    if (!PreGuandaoWeaponTransform.IsSet())
    {
        PreGuandaoWeaponTransform = PrimaryWeaponMesh->GetRelativeTransform();
    }
    // The Warlord preview uses a Z-aligned prop with its center 28 cm beyond the grip midpoint.
    PrimaryWeaponMesh->SetWorldLocationAndRotation((Left + Right) * 0.5 + Axis * 28.0,
        FRotationMatrix::MakeFromZ(Axis).ToQuat());
}

void APoyingHeroCharacter::RefreshMovementSpeed()
{
    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        const float EffectiveBaseSpeed = bIsMounted
            ? MountedMoveSpeedCm
            : (bIsSprinting ? SprintSpeedCm : WalkSpeedCm);
        const bool bFever = CombatComponent && CombatComponent->IsComboFeverActive();
        MoveComp->MaxWalkSpeed = EffectiveBaseSpeed * (bFever ? 1.10f : 1.0f);
    }
}

void APoyingHeroCharacter::ActivateValorBuff(float DurationSeconds)
{
    if (DurationSeconds > 0.f)
    {
        ValorBuffTimer = FMath::Max(ValorBuffTimer, DurationSeconds);
    }
}

void APoyingHeroCharacter::ToggleMount()
{
    if (!bIsMounted && !IsAlive())
    {
        return;
    }
    SetMounted(!bIsMounted);
}

void APoyingHeroCharacter::SetMounted(bool bNewMounted)
{
    if (bIsMounted == bNewMounted)
    {
        return;
    }

    ResetAirborneJuggleState();
    bIsMounted = bNewMounted;
    GallopAnimPhase = 0.f;
    HoofDustTimer = 0.f;
    TrampleCooldownMap.Reset();

    if (WarhorseRoot)
    {
        WarhorseRoot->SetRelativeLocation(FVector(0.f, 0.f, WarhorseBaseZ));
        WarhorseRoot->SetRelativeRotation(FRotator::ZeroRotator);
        WarhorseRoot->SetVisibility(bIsMounted, true);
        WarhorseRoot->SetHiddenInGame(!bIsMounted, true);
    }

    auto ResetLegRot = [](UStaticMeshComponent* LegMesh)
    {
        if (LegMesh)
        {
            LegMesh->SetRelativeRotation(FRotator::ZeroRotator);
        }
    };
    ResetLegRot(WarhorseLegFLMesh);
    ResetLegRot(WarhorseLegFRMesh);
    ResetLegRot(WarhorseLegBLMesh);
    ResetLegRot(WarhorseLegBRMesh);

    ApplyMountVisualOffsets(bIsMounted);
    RefreshMovementSpeed();
}

void APoyingHeroCharacter::InitializeWarhorseVisuals()
{
    UMaterialInterface* BaseMat = SilhouetteBaseMaterial.Get();
    if (!BaseMat)
    {
        BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        SilhouetteBaseMaterial = BaseMat;
    }
    if (!BaseMat)
    {
        return;
    }

    auto CreateTintedMID = [this, BaseMat](TObjectPtr<UMaterialInstanceDynamic>& TargetMID, const FLinearColor& TintColor) -> UMaterialInstanceDynamic*
    {
        if (!TargetMID)
        {
            TargetMID = UMaterialInstanceDynamic::Create(BaseMat, this);
        }
        if (TargetMID)
        {
            TargetMID->SetVectorParameterValue(TEXT("Color"), TintColor);
            TargetMID->SetVectorParameterValue(TEXT("BaseColor"), TintColor);
        }
        return TargetMID.Get();
    };

    const FLinearColor RedHareCoatColor(0.36f, 0.08f, 0.05f, 1.f);
    const FLinearColor BronzeBardingColor(0.72f, 0.50f, 0.18f, 1.f);
    const FLinearColor DarkManeColor(0.08f, 0.05f, 0.05f, 1.f);

    UMaterialInstanceDynamic* CoatMID = CreateTintedMID(WarhorseCoatMID, RedHareCoatColor);
    UMaterialInstanceDynamic* BardingMID = CreateTintedMID(WarhorseBardingMID, BronzeBardingColor);
    UMaterialInstanceDynamic* ManeMID = CreateTintedMID(WarhorseManeMID, DarkManeColor);

    auto AssignMat = [](UStaticMeshComponent* MeshComp, UMaterialInstanceDynamic* Mat)
    {
        if (MeshComp && Mat)
        {
            MeshComp->SetMaterial(0, Mat);
        }
    };

    AssignMat(WarhorseBodyMesh, CoatMID);
    AssignMat(WarhorseNeckMesh, CoatMID);
    AssignMat(WarhorseHeadMesh, CoatMID);
    AssignMat(WarhorseLegFLMesh, CoatMID);
    AssignMat(WarhorseLegFRMesh, CoatMID);
    AssignMat(WarhorseLegBLMesh, CoatMID);
    AssignMat(WarhorseLegBRMesh, CoatMID);

    AssignMat(WarhorseBardingMesh, BardingMID);
    AssignMat(WarhorseSaddleMesh, BardingMID);
    AssignMat(WarhorseHeadArmorMesh, BardingMID);

    AssignMat(WarhorseManeMesh, ManeMID);
    AssignMat(WarhorseTailMesh, ManeMID);
}

void APoyingHeroCharacter::ApplyMountVisualOffsets(bool bMounted)
{
    const float ZOffset = bMounted ? MountRiderZOffsetCm : 0.f;

    auto SetCompRelativeZ = [ZOffset](USceneComponent* Comp, float BaseZ)
    {
        if (Comp)
        {
            FVector RelLoc = Comp->GetRelativeLocation();
            RelLoc.Z = static_cast<double>(BaseZ + ZOffset);
            Comp->SetRelativeLocation(RelLoc);
        }
    };

    SetCompRelativeZ(GetMesh(), CachedSkelMeshBaseZ);
    SetCompRelativeZ(BodyVisualMesh, CachedBodyBaseZ);
    SetCompRelativeZ(HeadVisualMesh, CachedHeadBaseZ);
    SetCompRelativeZ(ShouldersVisualMesh, CachedShouldersBaseZ);
    SetCompRelativeZ(HelmetCrestMesh, CachedHelmetCrestBaseZ);
    SetCompRelativeZ(WeaponPivot, CachedWeaponPivotBaseZ);
}

void APoyingHeroCharacter::UpdateMountedCavalry(float DeltaSeconds)
{
    if (!bIsMounted)
    {
        return;
    }

    // Decay per-enemy trample cooldowns
    for (auto It = TrampleCooldownMap.CreateIterator(); It; ++It)
    {
        It.Value() -= DeltaSeconds;
        if (!It.Key().IsValid() || It.Value() <= 0.f)
        {
            It.RemoveCurrent();
        }
    }

    const float Speed2D = static_cast<float>(GetVelocity().Size2D());

    // Animate galloping bob/pitch and leg stride on WarhorseRoot
    if (WarhorseRoot)
    {
        float TargetZ = WarhorseBaseZ;
        float TargetPitch = 0.f;
        float FrontLegPitch = 0.f;
        float BackLegPitch = 0.f;

        if (Speed2D > 40.f)
        {
            const float SpeedAlpha = FMath::Clamp(Speed2D / FMath::Max(1.f, MountedMoveSpeedCm), 0.f, 1.f);
            GallopAnimPhase += DeltaSeconds * FMath::Lerp(6.5f, 14.5f, SpeedAlpha);
            TargetZ = WarhorseBaseZ + FMath::Sin(GallopAnimPhase) * (6.5f * SpeedAlpha);
            TargetPitch = FMath::Cos(GallopAnimPhase) * (5.0f * SpeedAlpha);
            FrontLegPitch = FMath::Sin(GallopAnimPhase) * (28.f * SpeedAlpha);
            BackLegPitch = -FMath::Sin(GallopAnimPhase) * (26.f * SpeedAlpha);
        }

        FVector CurLoc = WarhorseRoot->GetRelativeLocation();
        CurLoc.Z = static_cast<double>(FMath::FInterpTo(static_cast<float>(CurLoc.Z), TargetZ, DeltaSeconds, 14.f));
        WarhorseRoot->SetRelativeLocation(CurLoc);

        FRotator CurRot = WarhorseRoot->GetRelativeRotation();
        CurRot.Pitch = static_cast<double>(FMath::FInterpTo(static_cast<float>(CurRot.Pitch), TargetPitch, DeltaSeconds, 12.f));
        WarhorseRoot->SetRelativeRotation(CurRot);

        if (WarhorseLegFLMesh)
        {
            WarhorseLegFLMesh->SetRelativeRotation(FRotator(FrontLegPitch, 0.f, 0.f));
        }
        if (WarhorseLegFRMesh)
        {
            WarhorseLegFRMesh->SetRelativeRotation(FRotator(FrontLegPitch * 0.85f, 0.f, 0.f));
        }
        if (WarhorseLegBLMesh)
        {
            WarhorseLegBLMesh->SetRelativeRotation(FRotator(BackLegPitch, 0.f, 0.f));
        }
        if (WarhorseLegBRMesh)
        {
            WarhorseLegBRMesh->SetRelativeRotation(FRotator(BackLegPitch * 0.85f, 0.f, 0.f));
        }
    }

    if (!IsAlive() || Speed2D < TrampleMinSpeedCm)
    {
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    FVector Forward = GetActorForwardVector().GetSafeNormal2D();
    if (Forward.IsNearlyZero())
    {
        Forward = FVector::ForwardVector;
    }

    const FVector MyLoc = GetActorLocation();
    const FVector HoofGroundCenter(MyLoc.X, MyLoc.Y, MyLoc.Z + static_cast<double>(WarhorseBaseZ) + 4.0);

    // Periodic hoof dust ring while charging at cavalry speed
    HoofDustTimer += DeltaSeconds;
    if (HoofDustTimer >= 0.14f)
    {
        HoofDustTimer = 0.f;
        const FVector RearHoofPos = HoofGroundCenter - Forward * 48.f;
        DrawDebugCircle(World, RearHoofPos, 42.f, 16, FColor(215, 185, 130), false, 0.22f, 0, 2.2f, FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), false);
    }

    // Cavalry Trample Charge scan in front of the warhorse
    const FVector TrampleCenter = MyLoc + Forward * 85.f;
    const float TrampleRadiusSq = FMath::Square(TrampleRadiusCm);
    bool bTrampledAnyEnemy = false;

    for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
    {
        APoyingEnemyCharacter* Enemy = *It;
        if (!Enemy || !Enemy->IsAlive())
        {
            continue;
        }
        if (TrampleCooldownMap.Contains(Enemy))
        {
            continue;
        }

        const FVector EnemyLoc = Enemy->GetActorLocation();
        if (FMath::Abs(EnemyLoc.Z - MyLoc.Z) > 165.0)
        {
            continue;
        }
        if (FVector::DistSquared2D(TrampleCenter, EnemyLoc) > static_cast<double>(TrampleRadiusSq))
        {
            continue;
        }

        TrampleCooldownMap.Add(Enemy, TrampleEnemyCooldownSeconds);

        FPoyingHitRequest TrampleHit;
        TrampleHit.Attacker = this;
        TrampleHit.HitLocation = EnemyLoc;
        TrampleHit.KnockbackDir = Forward;
        TrampleHit.Damage = TrampleDamage;
        TrampleHit.KnockbackSpeedCm = 0.f;
        TrampleHit.LaunchVerticalSpeedCm = 0.f;
        TrampleHit.bBreaksFrontalShield = true;
        TrampleHit.bHeavyImpact = true;
        TrampleHit.PoiseDamage = 35.f;
        Enemy->ReceiveBladeHit(TrampleHit);

        Enemy->LaunchCharacter(Forward * 780.f + FVector(0.f, 0.f, 340.f), true, true);
        bTrampledAnyEnemy = true;
    }

    if (bTrampledAnyEnemy)
    {
        const FVector FrontHoofPos = HoofGroundCenter + Forward * 55.f;
        DrawDebugCircle(World, FrontHoofPos, 68.f, 20, FColor(235, 195, 120), false, 0.28f, 0, 3.2f, FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), false);
        DrawDebugCircle(World, FrontHoofPos + FVector(0.f, 0.f, 6.f), 105.f, 20, FColor(255, 220, 145), false, 0.24f, 0, 2.2f, FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), false);
        TriggerTrampleCameraShake(7.5f, 0.14f);
        if (AudioComponent)
        {
            AudioComponent->PlayCavalryTrampleSound();
        }
    }
}

void APoyingHeroCharacter::TriggerTrampleCameraShake(float Magnitude, float DurationSeconds)
{
    if (DurationSeconds <= 0.f || Magnitude <= 0.f)
    {
        return;
    }
    TrampleShakeMagnitude = FMath::Max(TrampleShakeMagnitude, Magnitude);
    TrampleShakeDuration = FMath::Max(TrampleShakeDuration, DurationSeconds);
    TrampleShakeRemaining = FMath::Max(TrampleShakeRemaining, DurationSeconds);
}

void APoyingHeroCharacter::UpdateTrampleCameraShake(float DeltaSeconds)
{
    (void)DeltaSeconds;
    if (!FollowCamera || TrampleShakeRemaining <= 0.f)
    {
        return;
    }

    const float RealDelta = static_cast<float>(FApp::GetDeltaTime());
    TrampleShakeRemaining = FMath::Max(0.f, TrampleShakeRemaining - RealDelta);
    if (TrampleShakeRemaining <= 0.f)
    {
        TrampleShakeMagnitude = 0.f;
        TrampleShakeDuration = 0.f;
        FollowCamera->SetRelativeLocation(FVector::ZeroVector);
        return;
    }

    const float Alpha = (TrampleShakeDuration > KINDA_SMALL_NUMBER)
        ? FMath::Clamp(TrampleShakeRemaining / TrampleShakeDuration, 0.f, 1.f)
        : 0.f;
    const float CurMag = TrampleShakeMagnitude * Alpha;
    const FVector ShakeOffset(
        FMath::FRandRange(-1.f, 1.f) * CurMag,
        FMath::FRandRange(-1.f, 1.f) * CurMag,
        FMath::FRandRange(-0.7f, 0.7f) * CurMag);
    FollowCamera->SetRelativeLocation(ShakeOffset);
}

void APoyingHeroCharacter::ToggleHardLockOn()
{
    if (HardLockTarget.IsValid())
    {
        ClearHardLockOn();
        return;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    AActor* BestTarget = nullptr;
    float BestDistSq = FMath::Square(HardLockMaxRangeCm);
    const FVector MyLoc = GetActorLocation();

    for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
    {
        APoyingEnemyCharacter* Candidate = *It;
        if (!Candidate || !Candidate->IsAlive())
        {
            continue;
        }
        const float DistSq = FVector::DistSquared(MyLoc, Candidate->GetActorLocation());
        if (DistSq < BestDistSq && HasClearLineOfSight(Candidate))
        {
            BestDistSq = DistSq;
            BestTarget = Candidate;
        }
    }

    if (BestTarget)
    {
        HardLockTarget = BestTarget;
        if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
        {
            MoveComp->bOrientRotationToMovement = false;
            MoveComp->bUseControllerDesiredRotation = true;
        }
    }
}

void APoyingHeroCharacter::ClearHardLockOn()
{
    HardLockTarget.Reset();
    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->bUseControllerDesiredRotation = false;
        MoveComp->bOrientRotationToMovement = true;
    }
}

void APoyingHeroCharacter::UpdateHardLockCamera(float DeltaSeconds)
{
    if (!HardLockTarget.IsValid())
    {
        return;
    }

    const APoyingCharacterBase* TargetChar = Cast<APoyingCharacterBase>(HardLockTarget.Get());
    const float Dist = FVector::Dist(GetActorLocation(), HardLockTarget->GetActorLocation());
    if ((TargetChar && !TargetChar->IsAlive()) || Dist > HardLockMaxRangeCm * 1.25f)
    {
        ClearHardLockOn();
        return;
    }

    if (Controller)
    {
        const FVector AimFrom = GetActorLocation() + FVector(0.f, 0.f, 60.f);
        const FVector AimTo = HardLockTarget->GetActorLocation() + FVector(0.f, 0.f, 40.f);
        const FRotator DesiredRot = (AimTo - AimFrom).Rotation();
        const FRotator CurrentRot = Controller->GetControlRotation();
        const FRotator Smoothed = FMath::RInterpTo(CurrentRot, FRotator(FMath::Clamp(DesiredRot.Pitch - 10.f, MinCameraPitchDeg, MaxCameraPitchDeg), DesiredRot.Yaw, 0.f), DeltaSeconds, HardLockCameraInterpSpeed);
        Controller->SetControlRotation(Smoothed);
    }

    if (UWorld* World = GetWorld())
    {
        const FVector ReticleCenter = HardLockTarget->GetActorLocation() + FVector(0.f, 0.f, 125.f);
        FVector ToHero = (GetActorLocation() - ReticleCenter).GetSafeNormal2D();
        if (ToHero.IsNearlyZero())
        {
            ToHero = FVector::ForwardVector;
        }
        const FVector RightAxis = FVector::CrossProduct(FVector::UpVector, ToHero).GetSafeNormal();
        const float AngleRad = static_cast<float>(World->GetTimeSeconds()) * 3.0f;
        const float CosA = FMath::Cos(AngleRad);
        const float SinA = FMath::Sin(AngleRad);
        const FVector RotAxisA = RightAxis * CosA + FVector::UpVector * SinA;
        const FVector RotAxisB = -RightAxis * SinA + FVector::UpVector * CosA;
        const FColor ReticleGold(255, 220, 40);

        DrawDebugCircle(World, ReticleCenter, 32.f, 4, ReticleGold, false, -1.f, 0, 3.5f, RotAxisA, RotAxisB, false);
        DrawDebugCircle(World, ReticleCenter, 32.f, 24, ReticleGold, false, -1.f, 0, 2.0f, RightAxis, FVector::UpVector, false);
    }
}

UAnimSequence* APoyingHeroCharacter::SelectGuandaoPose(EPoyingMoveType Move, bool bFalling, float Speed,
    float& Phase, float& Rate) const
{
    // A nonnegative phase samples the pose directly. Only idle and gait cycles free-run.
    const auto Clip = [this](EPoyingMoveType Key) { return GuandaoMoves.FindRef(Key).Get(); };
    if (ExecutionAnimRemaining > 0.f)
    {
        Phase = 1.f - ExecutionAnimRemaining / .55f;
        return Clip(EPoyingMoveType::C6_Finisher);
    }
    if (Move == EPoyingMoveType::Dodge || Move == EPoyingMoveType::Guard || Move == EPoyingMoveType::Musou)
    {
        Phase = CombatComponent->GetGuandaoClipProgress();
        return Clip(Move);
    }
    if (bAirPlungeActive && bFalling)
    {
        Phase = .40f * FMath::Clamp((1.25f - AirPlungeAnimTimer) / .22f, 0.f, 1.f);
        return Clip(EPoyingMoveType::AirSlam);
    }
    if (!bFalling && AirPlungeAnimTimer > 0.f)
    {
        Phase = 1.f - .475f * AirPlungeAnimTimer / .28f;
        return Clip(EPoyingMoveType::AirSlam);
    }
    if (bFalling && AirSlashAnimTimer > 0.f && GuandaoAirCombo.IsValidIndex(AirComboStep - 1))
    {
        Phase = 1.f - AirSlashAnimTimer / .28f;
        return GuandaoAirCombo[AirComboStep - 1].Get();
    }
    if (AttackFollowThroughTimer > 0.f && Move == EPoyingMoveType::Idle)
    {
        Phase = 1.f - AttackFollowThroughTimer / .32f;
        return Clip(EPoyingMoveType::Whirl);
    }
    if (Move != EPoyingMoveType::Idle)
    {
        Phase = CombatComponent->GetGuandaoClipProgress();
        return Clip(Move);
    }
    if (bFalling)
    {
        Phase = FMath::Clamp(.5f - static_cast<float>(GetVelocity().Z) / 1400.f, .10f, .88f);
        return GuandaoJump.Get();
    }
    if (Speed >= 25.f)
    {
        const bool bRun = bIsSprinting || Speed >= 360.f;
        UAnimSequence* Gait = bRun ? GuandaoRun.Get() : GuandaoWalk.Get();
        if (Gait)
        {
            // Stride length follows the foot contact interval in the authored cycle.
            Rate = Gait->GetPlayLength() * FMath::Clamp(Speed / (bRun ? 263.f : 142.f), .55f, 3.f);
        }
        return Gait;
    }
    return Clip(EPoyingMoveType::Idle);
}

void APoyingHeroCharacter::UpdateCharacterAnimation(float DeltaSeconds)
{
    USkeletalMeshComponent* SkelMesh = GetMesh();
    if (!SkelMesh || SkelMesh->GetSkeletalMeshAsset() == nullptr || SkelMesh->GetAnimationMode() != EAnimationMode::AnimationSingleNode)
    {
        return;
    }

    if (AirPlungeAnimTimer > 0.f)
    {
        AirPlungeAnimTimer = FMath::Max(0.f, AirPlungeAnimTimer - DeltaSeconds);
    }
    if (AirSlashAnimTimer > 0.f)
    {
        AirSlashAnimTimer = FMath::Max(0.f, AirSlashAnimTimer - DeltaSeconds);
    }

    const EPoyingMoveType CurrentMove = CombatComponent ? CombatComponent->GetCurrentMove() : EPoyingMoveType::Idle;
    const float Speed2D = static_cast<float>(GetVelocity().Size2D());
    const bool bHasMoveInput = !GetPendingMovementInputVector().IsNearlyZero();
    const UCharacterMovementComponent* MoveComp = GetCharacterMovement();
    const bool bIsFalling = (MoveComp != nullptr && MoveComp->IsFalling());
    const bool bIsDodging = (CurrentMove == EPoyingMoveType::Dodge);
    const bool bPlayingDeath = (!IsAlive() && DeathAnim != nullptr);
    const bool bPlayingExecution = (!bPlayingDeath && ExecutionAnimRemaining > 0.f);
    const bool bInSuperArmor = bPlayingExecution || (CurrentMove == EPoyingMoveType::Musou) || (CombatComponent && CombatComponent->HasSuperArmor());
    const bool bPlayingHitReact = (!bPlayingDeath && !bPlayingExecution && HitReactAnimTimer > 0.f && HitReactAnim != nullptr && !bInSuperArmor);
    const bool bPerformingMove = (CurrentMove != EPoyingMoveType::Idle);

    UAnimSequence* TargetAnim = nullptr;
    bool bLoop = true;
    float TargetPlayRate = 1.0f;

    float GuandaoPhase = -1.f;
    if (WeaponStyle == EPoyingWeaponStyle::Guandao && CombatComponent && !GuandaoMoves.IsEmpty()
        && !bPlayingDeath && !bPlayingHitReact)
    {
        TargetAnim = SelectGuandaoPose(CurrentMove, bIsFalling, Speed2D, GuandaoPhase, TargetPlayRate);
    }
    bUseGuandaoGrip = TargetAnim != nullptr;
    if (bUseGuandaoGrip)
    {
        bLoop = GuandaoPhase < 0.f;
        LastCombatAnim = nullptr;
        AttackFollowThroughTimer = FMath::Max(0.f, AttackFollowThroughTimer - DeltaSeconds);
        if (bIsDodging || bPlayingExecution)
        {
            AirPlungeAnimTimer = 0.f;
            bAirPlungeActive = false;
        }
    }
    else if (bPlayingDeath)
    {
        AttackFollowThroughTimer = 0.f;
        AirPlungeAnimTimer = 0.f;
        bAirPlungeActive = false;
        LastCombatAnim = nullptr;
        bLoop = false;
        TargetAnim = DeathAnim.Get();
        TargetPlayRate = 1.0f;
    }
    else if (bPlayingExecution)
    {
        AttackFollowThroughTimer = 0.f;
        AirPlungeAnimTimer = 0.f;
        bAirPlungeActive = false;
        LastCombatAnim = nullptr;
        bLoop = false;
        TargetAnim = MusouAnim ? MusouAnim.Get() : (GuardBreakAnim ? GuardBreakAnim.Get() : (HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get()));
        TargetPlayRate = 1.45f;
    }
    else if (bPlayingHitReact)
    {
        AttackFollowThroughTimer = 0.f;
        AirPlungeAnimTimer = 0.f;
        bAirPlungeActive = false;
        LastCombatAnim = nullptr;
        bLoop = false;
        TargetAnim = HitReactAnim.Get();
        TargetPlayRate = 1.2f;
    }
    else if (bAirPlungeActive && bIsFalling && !bIsDodging)
    {
        AirPlungeAnimTimer = FMath::Max(AirPlungeAnimTimer, 0.28f);
        AttackFollowThroughTimer = 0.f;
        bLoop = false;
        TargetAnim = JumpAttackAnim ? JumpAttackAnim.Get()
            : (HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get());
        TargetPlayRate = 0.52f;
    }
    else if (!bPerformingMove)
    {
        // Strict 1-click = 1-single-slash: do not extend attack clips with a post-Idle follow-through hold.
        // Only explicit Switch-Cancel spins (ToggleWeaponStyle) set AttackFollowThroughTimer > 0.
        if (bIsFalling && AirSlashAnimTimer > 0.f && LastCombatAnim != nullptr)
        {
            bLoop = false;
            TargetPlayRate = 1.30f;
            TargetAnim = LastCombatAnim.Get();
        }
        else if (!bIsFalling && AirPlungeAnimTimer > 0.f && !bIsDodging)
        {
            bLoop = false;
            TargetAnim = JumpAttackAnim ? JumpAttackAnim.Get()
                : (HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get());
            TargetPlayRate = 1.15f;
        }
        else if (AttackFollowThroughTimer > 0.f && Speed2D < 35.f && !bHasMoveInput && !bIsFalling && !bIsDodging && LastCombatAnim != nullptr)
        {
            AttackFollowThroughTimer = FMath::Max(0.f, AttackFollowThroughTimer - DeltaSeconds);
            bLoop = false;
            TargetAnim = LastCombatAnim.Get();
            TargetPlayRate = LastCombatAnimPlayRate;
        }
        else
        {
            AttackFollowThroughTimer = 0.f;
            AirPlungeAnimTimer = 0.f;
            LastCombatAnim = nullptr;
            bLoop = true;
            if (Speed2D >= 25.f)
            {
                if (bIsSprinting || Speed2D >= 360.f)
                {
                    TargetAnim = RunAnim ? RunAnim.Get() : (WalkAnim ? WalkAnim.Get() : IdleAnim.Get());
                    TargetPlayRate = 1.0f;
                }
                else
                {
                    TargetAnim = WalkAnim ? WalkAnim.Get() : (RunAnim ? RunAnim.Get() : IdleAnim.Get());
                    TargetPlayRate = FMath::Clamp(Speed2D / 220.f, 0.85f, 1.25f);
                }
            }
            else
            {
                TargetAnim = IdleAnim.Get();
                TargetPlayRate = 1.0f;
            }
        }
    }
    else if (bIsDodging)
    {
        AttackFollowThroughTimer = 0.f;
        AirPlungeAnimTimer = 0.f;
        bAirPlungeActive = false;
        LastCombatAnim = nullptr;
        bLoop = false;
        TargetAnim = DodgeAnim ? DodgeAnim.Get() : (RunAnim ? RunAnim.Get() : IdleAnim.Get());
    }
    else if (CurrentMove == EPoyingMoveType::Guard)
    {
        AttackFollowThroughTimer = 0.f;
        LastCombatAnim = nullptr;
        bLoop = true;
        TargetAnim = IdleAnim ? IdleAnim.Get() : RunAnim.Get();
    }
    else if (CurrentMove == EPoyingMoveType::Musou)
    {
        AttackFollowThroughTimer = 0.f;
        LastCombatAnim = nullptr;
        bLoop = true;
        TargetAnim = MusouAnim ? MusouAnim.Get() : (HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get());
    }
    else
    {
        AttackFollowThroughTimer = 0.f;
        bLoop = false;
        if (bIsFalling || AirPlungeAnimTimer > 0.f)
        {
            TargetAnim = JumpAttackAnim ? JumpAttackAnim.Get()
                : (HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get());
            TargetPlayRate = bIsFalling ? 0.52f : 1.15f;
        }
        else
        {
            // Keep TargetPlayRate = 1.0f so GlobalAnimRateScale cleanly owns the 3-phase PlayRate curve.
            TargetPlayRate = 1.0f;
            switch (CurrentMove)
            {
            case EPoyingMoveType::Light:
            case EPoyingMoveType::Light4:
            case EPoyingMoveType::Whirl:
                TargetAnim = LightAttackAnim ? LightAttackAnim.Get() : HeavyAttackAnim.Get();
                break;
            case EPoyingMoveType::Return:
            case EPoyingMoveType::Light5:
                TargetAnim = LightAttackAnim2 ? LightAttackAnim2.Get()
                    : (LightAttackAnim ? LightAttackAnim.Get() : HeavyAttackAnim.Get());
                break;
            case EPoyingMoveType::Chop:
                TargetAnim = LightAttackAnim3 ? LightAttackAnim3.Get()
                    : (LightAttackAnim2 ? LightAttackAnim2.Get()
                        : (LightAttackAnim ? LightAttackAnim.Get() : HeavyAttackAnim.Get()));
                break;
            case EPoyingMoveType::Light6:
                TargetAnim = GuardBreakAnim ? GuardBreakAnim.Get()
                    : (HeavyAttackAnim ? HeavyAttackAnim.Get()
                        : (LightAttackAnim3 ? LightAttackAnim3.Get() : LightAttackAnim.Get()));
                break;
            case EPoyingMoveType::AirSlam:
            case EPoyingMoveType::Lift:
            case EPoyingMoveType::C5_LaunchWave:
                TargetAnim = JumpAttackAnim ? JumpAttackAnim.Get()
                    : (HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get());
                break;
            case EPoyingMoveType::Sweep:
            case EPoyingMoveType::C3_Rush:
            case EPoyingMoveType::C6_Finisher:
                TargetAnim = GuardBreakAnim ? GuardBreakAnim.Get()
                    : (HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get());
                break;
            default:
                TargetAnim = LightAttackAnim ? LightAttackAnim.Get() : HeavyAttackAnim.Get();
                break;
            }
        }

        if (TargetAnim != nullptr)
        {
            LastCombatAnim = TargetAnim;
            LastCombatAnimPlayRate = TargetPlayRate;
        }
    }

    const bool bAnimChanged = (TargetAnim != ActivePlayedAnim.Get());
    const bool bNewCombatMove = (!bPlayingDeath && !bPlayingExecution && !bPlayingHitReact && CurrentMove != LastAnimMove && CurrentMove != EPoyingMoveType::Idle);
    const bool bKeepAirPlungePlaying = (bAirPlungeActive && bIsFalling && TargetAnim == ActivePlayedAnim.Get());

    if (TargetAnim && (bAnimChanged || (bNewCombatMove && !bKeepAirPlungePlaying)))
    {
        SkelMesh->PlayAnimation(TargetAnim, bLoop);
        ActivePlayedAnim = TargetAnim;
    }
    if (TargetAnim)
    {
        if (bUseGuandaoGrip && !bLoop)
        {
            TargetPlayRate = 0.f;
            SkelMesh->SetPosition(FMath::Clamp(GuandaoPhase, 0.f, 1.f) * TargetAnim->GetPlayLength(), false);
        }
        SkelMesh->SetPlayRate(TargetPlayRate);
    }

    LastAnimMove = CurrentMove;
}

AActor* APoyingHeroCharacter::FindSoftLockTarget(float SearchRadiusCm, float HalfConeDeg) const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    const FVector MyLoc = GetActorLocation();
    const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
    const float MinDot = FMath::Cos(FMath::DegreesToRadians(HalfConeDeg));

    AActor* BestTarget = nullptr;
    float BestDistSq = FMath::Square(SearchRadiusCm);

    for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
    {
        APoyingEnemyCharacter* Candidate = *It;
        if (!Candidate || !Candidate->IsAlive())
        {
            continue;
        }
        const FVector ToTarget = Candidate->GetActorLocation() - MyLoc;
        const float DistSq = ToTarget.SizeSquared2D();
        if (DistSq < 400.f || DistSq > BestDistSq)
        {
            continue;
        }
        const float Dot = FVector::DotProduct(Forward, ToTarget.GetSafeNormal2D());
        if (Dot >= MinDot && HasClearLineOfSight(Candidate))
        {
            BestDistSq = DistSq;
            BestTarget = Candidate;
        }
    }

    return BestTarget;
}

bool APoyingHeroCharacter::ReceiveEnemyHit(int32 Damage, const FVector& AttackerLocation)
{
    if (!IsAlive() || HurtInvulnRemaining > 0.f || Damage <= 0)
    {
        return false;
    }

    if (CombatComponent)
    {
        const EPoyingMoveType Move = CombatComponent->GetCurrentMove();
        const float MoveElapsed = CombatComponent->GetMoveElapsedSeconds();

        if (Move == EPoyingMoveType::Musou)
        {
            return false;
        }
        if (Move == EPoyingMoveType::Dodge)
        {
            if (MoveElapsed < 0.20f)
            {
                CombatComponent->TriggerJustDodge();
            }
            return false;
        }
        if (Move == EPoyingMoveType::Guard)
        {
            if (MoveElapsed <= 0.22f)
            {
                CombatComponent->TriggerPerfectParry(AttackerLocation);
                if (UGameInstance* GI = GetGameInstance())
                {
                    if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
                    {
                        Platform->PlayControllerRumble(0.55f, 0.14f);
                    }
                }
                return false;
            }
            // Normal block absorbs light hits and reduces heavy hits to 1
            if (Damage <= 1)
            {
                HurtInvulnRemaining = 0.25f;
                return false;
            }
            Damage = 1;
        }

        if (!CombatComponent->HasSuperArmor())
        {
            CombatComponent->ResetComboOnDamage();
        }
    }

    ResetAirborneJuggleState();
    SetCurrentHP(CurrentHP - Damage);
    if (IsAlive())
    {
        HitReactAnimTimer = 0.32f;
    }
    else
    {
        HitReactAnimTimer = 0.f;
        if (bIsMounted)
        {
            SetMounted(false);
        }
    }
    TriggerHitFlash(0.18f);
    HurtInvulnRemaining = (Damage > 1) ? 0.75f : 0.65f;

    if (UGameInstance* GI = GetGameInstance())
    {
        if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
        {
            Platform->PlayControllerRumble(Damage > 1 ? 0.85f : 0.45f, Damage > 1 ? 0.22f : 0.12f);
        }
    }

    return true;
}

bool APoyingHeroCharacter::HasClearLineOfSight(const AActor* Target) const
{
    if (!Target || !GetWorld())
    {
        return false;
    }
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(PoyingLineOfSight), false, this);
    Params.AddIgnoredActor(Target);
    const FVector Start = GetActorLocation() + FVector(0.f, 0.f, 50.f);
    const FVector End = Target->GetActorLocation() + FVector(0.f, 0.f, 50.f);
    return !GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);
}

APoyingEnemyCharacter* APoyingHeroCharacter::FindExecutableEnemy(float MaxRangeCm) const
{
    if (!IsAlive())
    {
        return nullptr;
    }
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    const FVector MyLoc = GetActorLocation();
    const double MaxRangeSq = static_cast<double>(MaxRangeCm) * static_cast<double>(MaxRangeCm);
    APoyingEnemyCharacter* BestTarget = nullptr;
    double BestDistSq = MaxRangeSq;

    for (TActorIterator<APoyingEnemyCharacter> It(World); It; ++It)
    {
        APoyingEnemyCharacter* Candidate = *It;
        if (!Candidate || !Candidate->IsExecutable())
        {
            continue;
        }
        const FVector CandidateLoc = Candidate->GetActorLocation();
        if (FMath::Abs(CandidateLoc.Z - MyLoc.Z) > 200.0)
        {
            continue;
        }
        const double DistSq = FVector::DistSquared2D(MyLoc, CandidateLoc);
        if (DistSq <= BestDistSq)
        {
            BestDistSq = DistSq;
            BestTarget = Candidate;
        }
    }

    return BestTarget;
}

void APoyingHeroCharacter::RefreshExecutableEnemyCache()
{
    if (!IsAlive() || ExecutionSlowMoRemaining > 0.f)
    {
        CachedExecutableTarget.Reset();
        bHasExecutableEnemyNearby = false;
        return;
    }

    APoyingEnemyCharacter* BestTarget = FindExecutableEnemy(360.f);
    CachedExecutableTarget = BestTarget;
    bHasExecutableEnemyNearby = (BestTarget != nullptr);
}

bool APoyingHeroCharacter::HasExecutableEnemyNearby() const
{
    return bHasExecutableEnemyNearby
        && CachedExecutableTarget.IsValid()
        && CachedExecutableTarget->IsExecutable();
}

bool APoyingHeroCharacter::TryExecuteBrokenEnemy()
{
    if (!IsAlive() || ExecutionSlowMoRemaining > 0.f || ExecutionAnimRemaining > 0.f)
    {
        return false;
    }

    APoyingEnemyCharacter* Target = FindExecutableEnemy(360.f);
    if (!Target)
    {
        return false;
    }

    UWorld* World = GetWorld();
    if (!World)
    {
        return false;
    }

    // Dismount cleanly if mounted and reset any airborne hover gravity
    ResetAirborneJuggleState();
    if (bIsMounted)
    {
        SetMounted(false);
    }

    // Snap/dash hero to 120 cm in front of the target, facing them cleanly
    const FVector HeroLoc = GetActorLocation();
    const FVector TargetLoc = Target->GetActorLocation();
    FVector FromTarget = (HeroLoc - TargetLoc).GetSafeNormal2D();
    if (FromTarget.IsNearlyZero())
    {
        FromTarget = -GetActorForwardVector().GetSafeNormal2D();
        if (FromTarget.IsNearlyZero())
        {
            FromTarget = -FVector::ForwardVector;
        }
    }

    FVector DashLoc = TargetLoc + FromTarget * 120.f;
    DashLoc.Z = HeroLoc.Z;
    SetActorLocation(DashLoc, true);

    FVector Forward = (TargetLoc - GetActorLocation()).GetSafeNormal2D();
    if (Forward.IsNearlyZero())
    {
        Forward = -FromTarget;
    }
    SetActorRotation(FRotator(0.f, Forward.Rotation().Yaw, 0.f));

    // Play MusouAnim (or GuardBreakAnim) once with dramatic speed
    ExecutionAnimRemaining = 0.55f;
    HurtInvulnRemaining = FMath::Max(HurtInvulnRemaining, 0.65f);
    if (USkeletalMeshComponent* SkelMesh = GetMesh())
    {
        if (SkelMesh->GetSkeletalMeshAsset() != nullptr && SkelMesh->GetAnimationMode() == EAnimationMode::AnimationSingleNode)
        {
            UAnimSequence* ExecAnim = MusouAnim ? MusouAnim.Get() : (GuardBreakAnim ? GuardBreakAnim.Get() : (HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get()));
            if (ExecAnim)
            {
                SkelMesh->PlayAnimation(ExecAnim, false);
                SkelMesh->SetPlayRate(1.45f);
                ActivePlayedAnim = ExecAnim;
            }
        }
    }

    // Trigger 0.45s real-time cinematic slow-motion window
    ExecutionSlowMoRemaining = 0.45f;
    UGameplayStatics::SetGlobalTimeDilation(World, 0.25f);
    CustomTimeDilation = 2.8f;

    // Brief FOV zoom pulse + strong camera shake + controller rumble
    if (FollowCamera)
    {
        ExecutionFovOffset = -12.f;
        FollowCamera->SetFieldOfView(BaseHeroCameraFov + ExecutionFovOffset);
    }
    TriggerTrampleCameraShake(14.0f, 0.30f);
    if (AudioComponent)
    {
        AudioComponent->PlayExecutionSound();
    }

    if (UGameInstance* GI = GetGameInstance())
    {
        if (UPoyingPlatformSubsystem* Platform = GI->GetSubsystem<UPoyingPlatformSubsystem>())
        {
            Platform->PlayControllerRumble(0.95f, 0.30f);
        }
    }

    // Deal 140 unblockable execution damage & dramatic launch
    constexpr int32 ExecutionDamage = 140;
    const FVector LaunchImpulse = Forward * 820.f + FVector(0.f, 0.f, 360.f);
    Target->ReceiveExecutionFinisher(this, ExecutionDamage, LaunchImpulse);

    // Restore +0.25f (25%) Musou gauge and heal +1 HP
    if (CombatComponent)
    {
        CombatComponent->AddMusou(25.f);
        CombatComponent->OnHitConfirmed.Broadcast(Target, ExecutionDamage, false);
        CombatComponent->OnCalloutTriggered.Broadcast(EPoyingCalloutType::GuardBreak, 1.35f);
    }
    Heal(1);

    // Broadcast dramatic screen callout ("无双处决！")
    const FText ExecutionCallout = FText::FromString(TEXT("无双处决！"));
    OnExecutionFinisher.Broadcast(Target, ExecutionCallout);
    DrawDebugString(World, GetActorLocation() + FVector(0.f, 0.f, 175.f), TEXT("无双处决！"), nullptr, FColor(255, 215, 45), 1.4f, true, 2.2f);

    // Clear cache immediately so HUD prompt hides during cinematic
    CachedExecutableTarget.Reset();
    bHasExecutableEnemyNearby = false;
    ExecutableScanTimer = 0.f;

    return true;
}

void APoyingHeroCharacter::UpdateExecutionCinematic(float RealDelta)
{
    if (ExecutionAnimRemaining > 0.f)
    {
        ExecutionAnimRemaining = FMath::Max(0.f, ExecutionAnimRemaining - RealDelta);
    }

    if (ExecutionSlowMoRemaining > 0.f)
    {
        ExecutionSlowMoRemaining -= RealDelta;
        if (ExecutionSlowMoRemaining <= 0.f)
        {
            ExecutionSlowMoRemaining = 0.f;
            if (UWorld* World = GetWorld())
            {
                UGameplayStatics::SetGlobalTimeDilation(World, 1.f);
            }
            CustomTimeDilation = 1.f;
        }
        else if (!FMath::IsNearlyEqual(CustomTimeDilation, 2.8f))
        {
            CustomTimeDilation = 2.8f;
        }
    }

    if (FollowCamera && FMath::Abs(ExecutionFovOffset) > 0.01f)
    {
        ExecutionFovOffset = FMath::FInterpTo(ExecutionFovOffset, 0.f, RealDelta, 8.f);
        if (FMath::Abs(ExecutionFovOffset) <= 0.05f)
        {
            ExecutionFovOffset = 0.f;
        }
        FollowCamera->SetFieldOfView(BaseCameraFov + CameraFovKick + ExecutionFovOffset);
    }
}
