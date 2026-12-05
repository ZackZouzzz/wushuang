#include "CampGameMode.h"
#include "CampTrainingProfile.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

void ACampPawn::SetupPlayerInputComponent(UInputComponent* PlayerInput)
{
    Super::SetupPlayerInputComponent(PlayerInput);
    ReleaseControls();
    auto* Input = CastChecked<UEnhancedInputComponent>(PlayerInput);
    auto* PC = CastChecked<APlayerController>(GetController());
    auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
    if (!Subsystem) return;

    Controls = NewObject<UInputMappingContext>(this);
    MoveAction = NewObject<UInputAction>(Controls);
    MoveAction->ValueType = EInputActionValueType::Axis2D;
    MoveAction->AccumulationBehavior = EInputActionAccumulationBehavior::Cumulative;
    for (const FKey Key : { EKeys::W, EKeys::A, EKeys::S, EKeys::D })
    {
        auto& Mapping = Controls->MapKey(MoveAction, Key);
        if (Key == EKeys::A || Key == EKeys::S)
            Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(Controls));
        if (Key == EKeys::W || Key == EKeys::S)
            Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Controls));
    }
    Controls->MapKey(MoveAction, EKeys::Gamepad_Left2D).Modifiers.Add(NewObject<UInputModifierDeadZone>(Controls));
    Input->BindActionValue(MoveAction);

    auto Button = [this](std::initializer_list<FKey> Keys)
    {
        auto* Action = NewObject<UInputAction>(Controls);
        for (const FKey Key : Keys) Controls->MapKey(Action, Key);
        return Action;
    };
    Input->BindAction(Button({EKeys::J,EKeys::LeftMouseButton,EKeys::Gamepad_FaceButton_Left}), ETriggerEvent::Started,
        this, &ACampPawn::RequestCombatAction, camp::Key::Light);
    Input->BindAction(Button({EKeys::K,EKeys::RightMouseButton,EKeys::Gamepad_FaceButton_Top}), ETriggerEvent::Started,
        this, &ACampPawn::RequestCombatAction, camp::Key::Heavy);
    Input->BindAction(Button({EKeys::E,EKeys::Gamepad_RightShoulder}), ETriggerEvent::Started,
        this, &ACampPawn::RequestCombatAction, camp::Key::Guard);
    Input->BindAction(Button({EKeys::L,EKeys::U,EKeys::Gamepad_FaceButton_Right}), ETriggerEvent::Started,
        this, &ACampPawn::RequestCombatAction, camp::Key::Musou);
    Input->BindAction(Button({EKeys::SpaceBar,EKeys::Gamepad_FaceButton_Bottom}), ETriggerEvent::Started,
        this, &ACampPawn::RequestCombatAction, camp::Key::Dodge);
    Input->BindAction(Button({EKeys::F,EKeys::MiddleMouseButton,EKeys::Gamepad_RightThumbstick}), ETriggerEvent::Started,
        this, &ACampPawn::ToggleLockTarget);
    Input->BindAction(Button({EKeys::R,EKeys::Gamepad_Special_Left}), ETriggerEvent::Started,this,&ACampPawn::ResetDrill);
    Input->BindAction(Button({EKeys::Enter,EKeys::C}), ETriggerEvent::Started,this,&ACampPawn::RetryOrReset);
    Input->BindAction(Button({EKeys::Tab}), ETriggerEvent::Started,this,&ACampPawn::CycleGameMode);
    Input->BindAction(Button({EKeys::Q}), ETriggerEvent::Started,this,&ACampPawn::ToggleWeaponStyle);
    Input->BindAction(Button({EKeys::P,EKeys::Gamepad_Special_Right}), ETriggerEvent::Started,this,&ACampPawn::TogglePause);
    Input->BindAction(Button({EKeys::M}), ETriggerEvent::Started,this,&ACampPawn::ToggleSound);
    Input->BindAction(Button({EKeys::F3}), ETriggerEvent::Started,this,&ACampPawn::ToggleBlade);
    LocalInput = Subsystem;
    Subsystem->AddMappingContext(Controls, 0);
}

void ACampPawn::ReleaseControls()
{
    if (LocalInput.IsValid() && Controls) LocalInput->RemoveMappingContext(Controls);
    LocalInput.Reset();
}

void ACampPawn::UnPossessed()
{
    ReleaseControls();
    Super::UnPossessed();
}

void ACampPawn::EndPlay(const EEndPlayReason::Type Reason)
{
    ReleaseControls();
    Super::EndPlay(Reason);
}

void ACampPawn::RequestCombatAction(camp::Key Key)
{
    if (!bTrainingPaused) Game.press(Key);
}

void ACampPawn::ResetDrill()
{
    Game.reset();
    const auto* Profile = TrainingProfile ? TrainingProfile.Get() : GetDefault<UCampTrainingProfile>();
    Game.timing.inputBuffer = Profile->InputBufferMs * .001f;
    Game.timing.lightStop = Profile->LightStopMs * .001f;
    Game.timing.sweepStop = Profile->SweepStopMs * .001f;
    Game.timing.guardStop = Profile->GuardStopMs * .001f;
    Game.timing.maxSweepStop = Profile->MaxSweepStopMs * .001f;
    CameraShakeScale = Profile->ShakeScale;
    Accumulator = 0;
    bTrainingPaused = false;
}

void ACampPawn::RetryOrReset()
{
    if (!Game.done()) return;
    if (Game.hp <= 0 && Game.mode == camp::GameMode::Campaign) Game.retryStage();
    else Game.reset();
    Accumulator = 0;
    bTrainingPaused = false;
}

void ACampPawn::CycleGameMode()
{
    if (Game.mode == camp::GameMode::Campaign) Game.setMode(camp::GameMode::Drill);
    else if (Game.mode == camp::GameMode::Drill) Game.setMode(camp::GameMode::Siege);
    else Game.setMode(camp::GameMode::Campaign);
    ResetDrill();
}

void ACampPawn::TogglePause() { bTrainingPaused = !bTrainingPaused; }
void ACampPawn::ToggleWeaponStyle() { Game.toggleStyle(); }
void ACampPawn::ToggleLockTarget() { if (!bTrainingPaused) Game.toggleLockOn(); }
void ACampPawn::ToggleSound() { bMuted = !bMuted; }
void ACampPawn::ToggleBlade() { bShowBlade = !bShowBlade; }
