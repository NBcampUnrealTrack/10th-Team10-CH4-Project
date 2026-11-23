#include "Controller/T10PlayerController.h"
#include "Camera/CameraComponent.h"
#include "GameMode/T10GameModeBase.h"
#include "GameState/T10GameStateBase.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "Engine/LocalPlayer.h"
#include "InputCoreTypes.h"
#include "Components/InputComponent.h"

AT10PlayerController::AT10PlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
}

void AT10PlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (DefaultMappingCoontext)
		{
			Subsystem->AddMappingContext(DefaultMappingCoontext, 0);
		}
	}

	if (IsLocalController())
	{
		SetShowMouseCursor(true);
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockOnCapture);
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);
	}
}

void AT10PlayerController::PostProcessInput(float DeltaTime, bool bGamePaused)
{
	Super::PostProcessInput(DeltaTime, bGamePaused);

	if (!IsLocalController() || bGamePaused)
	{
		return;
	}

	const AT10GameStateBase* GameState = GetWorld()->GetGameState<AT10GameStateBase>();
	if (!GameState || !IsGameResultPhase(GameState->GetPhase()))
	{
		UpdateCamera(DeltaTime);
	}
}

void AT10PlayerController::UpdateCamera(float DeltaTime)
{
	AActor* ViewTarget = GetViewTarget();
	UCameraComponent* Camera = ViewTarget ? ViewTarget->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!Camera)
	{
		return;
	}

	const int32 ForwardInput = IsInputKeyDown(EKeys::W) - IsInputKeyDown(EKeys::S);
	const int32 RightInput = IsInputKeyDown(EKeys::D) - IsInputKeyDown(EKeys::A);
	double MouseX = 0.0;
	double MouseY = 0.0;
	if (IsInputKeyDown(EKeys::RightMouseButton))
	{
		GetInputMouseDelta(MouseX, MouseY);
	}
	if (ForwardInput == 0 && RightInput == 0 && MouseX == 0.0 && MouseY == 0.0)
	{
		return;
	}

	FRotator Rotation = Camera->GetComponentRotation();
	if (MouseX != 0.0 || MouseY != 0.0)
	{
		Rotation.Yaw = FRotator::NormalizeAxis(Rotation.Yaw + MouseX * CameraLookSensitivity);
		Rotation.Pitch = FMath::Clamp(Rotation.Pitch + MouseY * CameraLookSensitivity, -85.0, 75.0);
	}

	const FRotator Heading(0.0, Rotation.Yaw, 0.0);
	const FVector Movement = Heading.RotateVector(
		FVector(ForwardInput, RightInput, 0.0).GetClampedToMaxSize(1.0));
	const FVector Location = Camera->GetComponentLocation() + Movement * CameraMoveSpeed * DeltaTime;
	Camera->bUsePawnControlRotation = false;
	Camera->SetAbsolute(true, true, Camera->IsUsingAbsoluteScale());
	Camera->SetWorldLocationAndRotation(Location, Rotation);
}

void AT10PlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AT10PlayerController::OnEscapeInput)
			.bExecuteWhenPaused = true;
	}

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput)
	{
		UE_LOG(LogTemp, Error, TEXT("AT10PlayerController: EnhancedInputComponent No"));
		return;
	}

	if (PauseAction)
	{
		EnhancedInput->BindAction(PauseAction, ETriggerEvent::Started, this, &AT10PlayerController::OnPauseInput);
	}

	if (OptionsAction)
	{
		EnhancedInput->BindAction(OptionsAction, ETriggerEvent::Started, this, &AT10PlayerController::OnOptionsInput);
	}

	if (ToggleSpeedAction)
	{
		EnhancedInput->BindAction(ToggleSpeedAction, ETriggerEvent::Started, this, &AT10PlayerController::OnToggleSpeedInput);
	}
}

void AT10PlayerController::OnPauseInput()
{
	if (AT10GameModeBase* GM = GetWorld()->GetAuthGameMode<AT10GameModeBase>())
	{
		GM->RequestTogglePause();
	}
}

void AT10PlayerController::OnOptionsInput()
{
	if (!IsInputKeyDown(EKeys::Escape))
	{
		OnOptionRequested.Broadcast();
	}
}

void AT10PlayerController::OnEscapeInput()
{
	OnOptionRequested.Broadcast();
}

void AT10PlayerController::OnToggleSpeedInput()
{
	if (AT10GameModeBase* GM = GetWorld()->GetAuthGameMode<AT10GameModeBase>())
	{
		GM->RequestToggleGameSpeed();
	}
}
