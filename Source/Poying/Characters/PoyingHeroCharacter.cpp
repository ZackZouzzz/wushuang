#include "Characters/PoyingHeroCharacter.h"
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
#include "Platform/PoyingPlatformSubsystem.h"
#include "UI/PoyingMenuWidgets.h"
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
        MoveComp->MaxWalkSpeed = GuandaoMoveSpeedCm;
        MoveComp->BrakingDecelerationWalking = 2400.f;
    }

    CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
    CameraBoom->SetupAttachment(RootComponent);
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
    }

    if (FollowCamera)
    {
        BaseHeroCameraFov = FollowCamera->FieldOfView;
    }

    ApplyActiveWeaponSetup();

    if (USkeletalMeshComponent* SkelMesh = GetMesh())
    {
        if (SkelMesh->GetSkeletalMeshAsset() != nullptr && (IdleAnim != nullptr || RunAnim != nullptr))
        {
            SkelMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
            UAnimSequence* StartAnim = IdleAnim ? IdleAnim.Get() : RunAnim.Get();
            SkelMesh->PlayAnimation(StartAnim, true);
            ActivePlayedAnim = StartAnim;
            LastAnimMove = EPoyingMoveType::Idle;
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

    ExecutableScanTimer += RealDelta;
    if (ExecutableScanTimer >= 0.10f)
    {
        ExecutableScanTimer = 0.f;
        RefreshExecutableEnemyCache();
    }

    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        if (PC->WasInputKeyJustPressed(EKeys::M))
        {
            ToggleMount();
        }
        if (PC->WasInputKeyJustPressed(EKeys::F))
        {
            TryExecuteBrokenEnemy();
        }
    }
    if (!IsAlive() && bIsMounted)
    {
        SetMounted(false);
    }
    UpdateMountedCavalry(DeltaSeconds);
    UpdateTrampleCameraShake(DeltaSeconds);
    if (CombatComponent && CombatComponent->IsComboFeverActive())
    {
        FeverAuraDrawTimer += DeltaSeconds;
        if (FeverAuraDrawTimer >= 0.06f)
        {
            FeverAuraDrawTimer = 0.f;
            if (UWorld* World = GetWorld())
            {
                const float TimeSec = static_cast<float>(World->GetTimeSeconds());
                const float Pulse = 0.5f + 0.5f * FMath::Sin(TimeSec * 6.5f);
                const float OuterRadius = FMath::Lerp(68.f, 80.f, Pulse);
                const float InnerRadius = FMath::Lerp(46.f, 54.f, 1.f - Pulse);
                const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.f;
                const FVector FeetCenter = GetActorLocation() - FVector(0.f, 0.f, HalfHeight - 6.f);

                const float SwirlAngle = TimeSec * 4.2f;
                const FVector AxisX(FMath::Cos(SwirlAngle), FMath::Sin(SwirlAngle), 0.f);
                const FVector AxisY(-FMath::Sin(SwirlAngle), FMath::Cos(SwirlAngle), 0.f);

                const FColor CrimsonColor(220, 40, 35);
                const FColor GoldColor(255, 200, 55);

                DrawDebugCircle(World, FeetCenter, OuterRadius, 24, CrimsonColor, false, 0.08f, 0, 2.5f, AxisX, AxisY, false);
                DrawDebugCircle(World, FeetCenter + FVector(0.f, 0.f, 4.f), InnerRadius, 12, GoldColor, false, 0.08f, 0, 1.8f, AxisX, AxisY, false);
            }
        }
    }
    else
    {
        FeverAuraDrawTimer = 0.06f;
    }
    UpdateHardLockCamera(DeltaSeconds);
    UpdateCharacterAnimation(DeltaSeconds);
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
        TriggerAirborneJumpCleave();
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

void APoyingHeroCharacter::TriggerAirborneJumpCleave()
{
    AttackFollowThroughTimer = 0.f;
    if (AirPlungeAnimTimer <= 0.f)
    {
        FVector Forward = GetActorForwardVector().GetSafeNormal2D();
        if (Forward.IsNearlyZero())
        {
            Forward = FVector::ForwardVector;
        }
        LaunchCharacter(Forward * 260.f + FVector(0.f, 0.f, -920.f), false, true);
        AirPlungeAnimTimer = 0.45f;
    }
    if (CombatComponent)
    {
        CombatComponent->QueueCombatInput(EPoyingCombatInput::Heavy);
    }
}

void APoyingHeroCharacter::HandleDodge()
{
    AttackFollowThroughTimer = 0.f;
    AirPlungeAnimTimer = 0.f;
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
        PC->bShowMouseCursor = false;
        const FInputModeGameOnly InputMode;
        PC->SetInputMode(InputMode);
    }
}

void APoyingHeroCharacter::ToggleWeaponStyle()
{
    WeaponStyle = (WeaponStyle == EPoyingWeaponStyle::Guandao)
        ? EPoyingWeaponStyle::TwinHalberd
        : EPoyingWeaponStyle::Guandao;
    ApplyActiveWeaponSetup();
}

void APoyingHeroCharacter::ApplyActiveWeaponSetup()
{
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

void APoyingHeroCharacter::RefreshMovementSpeed()
{
    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        const float EffectiveBaseSpeed = bIsMounted ? MountedMoveSpeedCm : BaseMoveSpeedCm;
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

    const EPoyingMoveType CurrentMove = CombatComponent ? CombatComponent->GetCurrentMove() : EPoyingMoveType::Idle;
    const float Speed2D = static_cast<float>(GetVelocity().Size2D());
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

    if (bPlayingDeath)
    {
        AttackFollowThroughTimer = 0.f;
        AirPlungeAnimTimer = 0.f;
        LastCombatAnim = nullptr;
        bLoop = false;
        TargetAnim = DeathAnim.Get();
        TargetPlayRate = 1.0f;
    }
    else if (bPlayingExecution)
    {
        AttackFollowThroughTimer = 0.f;
        AirPlungeAnimTimer = 0.f;
        LastCombatAnim = nullptr;
        bLoop = false;
        TargetAnim = MusouAnim ? MusouAnim.Get() : (GuardBreakAnim ? GuardBreakAnim.Get() : (HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get()));
        TargetPlayRate = 1.45f;
    }
    else if (bPlayingHitReact)
    {
        AttackFollowThroughTimer = 0.f;
        AirPlungeAnimTimer = 0.f;
        LastCombatAnim = nullptr;
        bLoop = false;
        TargetAnim = HitReactAnim.Get();
        TargetPlayRate = 1.2f;
    }
    else if (!bPerformingMove)
    {
        if (AirPlungeAnimTimer > 0.f && Speed2D < 35.f && !bIsDodging)
        {
            bLoop = false;
            TargetAnim = JumpAttackAnim ? JumpAttackAnim.Get()
                : (HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get());
        }
        else if (AttackFollowThroughTimer > 0.f && Speed2D < 35.f && !bIsDodging && LastCombatAnim != nullptr)
        {
            AttackFollowThroughTimer = FMath::Max(0.f, AttackFollowThroughTimer - DeltaSeconds);
            bLoop = false;
            TargetAnim = LastCombatAnim.Get();
        }
        else
        {
            AttackFollowThroughTimer = 0.f;
            AirPlungeAnimTimer = 0.f;
            LastCombatAnim = nullptr;
            bLoop = true;
            TargetAnim = (Speed2D > 25.f && RunAnim) ? RunAnim.Get() : IdleAnim.Get();
        }
    }
    else if (bIsDodging)
    {
        AttackFollowThroughTimer = 0.f;
        AirPlungeAnimTimer = 0.f;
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
        bLoop = false;
        if (bIsFalling || AirPlungeAnimTimer > 0.f)
        {
            TargetAnim = JumpAttackAnim ? JumpAttackAnim.Get()
                : (HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get());
        }
        else
        {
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
            AttackFollowThroughTimer = 0.42f;
        }
    }

    const bool bAnimChanged = (TargetAnim != ActivePlayedAnim.Get());
    const bool bNewCombatMove = (!bPlayingDeath && !bPlayingExecution && !bPlayingHitReact && CurrentMove != LastAnimMove && CurrentMove != EPoyingMoveType::Idle);

    if (TargetAnim && (bAnimChanged || bNewCombatMove))
    {
        SkelMesh->PlayAnimation(TargetAnim, bLoop);
        SkelMesh->SetPlayRate(TargetPlayRate);
        ActivePlayedAnim = TargetAnim;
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

    // Dismount cleanly if mounted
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
        FollowCamera->SetFieldOfView(BaseHeroCameraFov + ExecutionFovOffset);
    }
}
