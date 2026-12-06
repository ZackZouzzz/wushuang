#include "Characters/PoyingHeroCharacter.h"
#include "Animation/AnimSequence.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/PoyingAudioComponent.h"
#include "Combat/PoyingBladeTraceComponent.h"
#include "Combat/PoyingBoonComponent.h"
#include "Combat/PoyingCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/PoyingWeaponDataAsset.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Platform/PoyingPlatformSubsystem.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UI/PoyingMenuWidgets.h"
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
    CameraBoom->TargetArmLength = 420.f;
    CameraBoom->SocketOffset = FVector(0.f, 35.f, 70.f);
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
}

void APoyingHeroCharacter::BeginPlay()
{
    Super::BeginPlay();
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
        if (CombatMappingContext)
        {
            if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
            {
                Subsystem->AddMappingContext(CombatMappingContext, 0);
            }
        }
    }
}

void APoyingHeroCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (HurtInvulnRemaining > 0.f)
    {
        HurtInvulnRemaining = FMath::Max(0.f, HurtInvulnRemaining - DeltaSeconds);
    }
    UpdateHardLockCamera(DeltaSeconds);
    UpdateCharacterAnimation();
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
    if (CombatComponent) CombatComponent->QueueCombatInput(EPoyingCombatInput::Light);
}

void APoyingHeroCharacter::HandleHeavyAttack()
{
    if (CombatComponent) CombatComponent->QueueCombatInput(EPoyingCombatInput::Heavy);
}

void APoyingHeroCharacter::HandleDodge()
{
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

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        if (ActiveData)
        {
            MoveComp->MaxWalkSpeed = ActiveData->MoveSpeedCm;
        }
        else
        {
            MoveComp->MaxWalkSpeed = (WeaponStyle == EPoyingWeaponStyle::TwinHalberd)
                ? TwinHalberdMoveSpeedCm
                : GuandaoMoveSpeedCm;
        }
    }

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
                PrimaryWeaponMesh->SetRelativeLocation(FVector::ZeroVector);
                PrimaryWeaponMesh->SetRelativeRotation(FRotator::ZeroRotator);
                const FVector CurScale = PrimaryWeaponMesh->GetRelativeScale3D();
                if (CurScale.Equals(FVector(0.08f, 1.9f, 0.14f), 0.01f) || CurScale.Equals(FVector(2.1f, 0.08f, 0.14f), 0.01f))
                {
                    PrimaryWeaponMesh->SetRelativeScale3D(FVector::OneVector);
                }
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

    if (CombatComponent)
    {
        CombatComponent->SetActiveWeaponData(ActiveData);
    }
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

    for (TActorIterator<APoyingCharacterBase> It(World); It; ++It)
    {
        APoyingCharacterBase* Candidate = *It;
        if (!Candidate || Candidate == this || !Candidate->IsAlive())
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
}

void APoyingHeroCharacter::UpdateCharacterAnimation()
{
    USkeletalMeshComponent* SkelMesh = GetMesh();
    if (!SkelMesh || SkelMesh->GetSkeletalMeshAsset() == nullptr || SkelMesh->GetAnimationMode() != EAnimationMode::AnimationSingleNode)
    {
        return;
    }

    const EPoyingMoveType CurrentMove = CombatComponent ? CombatComponent->GetCurrentMove() : EPoyingMoveType::Idle;
    UAnimSequence* TargetAnim = nullptr;
    bool bLoop = true;

    if (CurrentMove == EPoyingMoveType::Idle)
    {
        bLoop = true;
        TargetAnim = (GetVelocity().Size2D() > 25.f && RunAnim) ? RunAnim.Get() : IdleAnim.Get();
    }
    else if (CurrentMove == EPoyingMoveType::Dodge)
    {
        bLoop = false;
        TargetAnim = DodgeAnim ? DodgeAnim.Get() : (RunAnim ? RunAnim.Get() : IdleAnim.Get());
    }
    else if (CurrentMove == EPoyingMoveType::Musou)
    {
        bLoop = true;
        TargetAnim = MusouAnim ? MusouAnim.Get() : (HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get());
    }
    else if (CurrentMove == EPoyingMoveType::Sweep
        || CurrentMove == EPoyingMoveType::Lift
        || CurrentMove == EPoyingMoveType::C3_Rush
        || CurrentMove == EPoyingMoveType::Whirl
        || CurrentMove == EPoyingMoveType::C5_LaunchWave
        || CurrentMove == EPoyingMoveType::C6_Finisher
        || CurrentMove == EPoyingMoveType::AirSlam)
    {
        bLoop = false;
        TargetAnim = HeavyAttackAnim ? HeavyAttackAnim.Get() : LightAttackAnim.Get();
    }
    else
    {
        bLoop = false;
        TargetAnim = LightAttackAnim ? LightAttackAnim.Get() : HeavyAttackAnim.Get();
    }

    const bool bAnimChanged = (TargetAnim != ActivePlayedAnim.Get());
    const bool bNewCombatMove = (CurrentMove != LastAnimMove && CurrentMove != EPoyingMoveType::Idle);

    if (TargetAnim && (bAnimChanged || bNewCombatMove))
    {
        SkelMesh->PlayAnimation(TargetAnim, bLoop);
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

    for (TActorIterator<APoyingCharacterBase> It(World); It; ++It)
    {
        APoyingCharacterBase* Candidate = *It;
        if (!Candidate || Candidate == this || !Candidate->IsAlive())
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
