#include "Controller/T10PlayerController.h"
#include "Camera/CameraComponent.h"
#include "GameMode/T10GameModeBase.h"
#include "GameState/T10GameStateBase.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"

AT10PlayerController::AT10PlayerController()
{
	bShowMouseCursor = false;
	bEnableClickEvents = false;
	bEnableMouseOverEvents = false;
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
		SetUIInteractionEnabled(false);
	}
}

void AT10PlayerController::PostProcessInput(float DeltaTime, bool bGamePaused)
{
	Super::PostProcessInput(DeltaTime, bGamePaused);

	if (!IsLocalController())
	{
		return;
	}

	// Slate keeps modifier state while a widget owns keyboard focus or mouse capture.
	const bool bAltHeld = FSlateApplication::IsInitialized() &&
		FSlateApplication::Get().GetModifierKeys().IsAltDown();
	const AT10GameStateBase* GameState = GetWorld()->GetGameState<AT10GameStateBase>();
	const bool bShowUI = bAltHeld || (GameState && IsGameResultPhase(GameState->GetPhase()));
	if (bShowUI != bUIInteractionEnabled)
	{
		SetUIInteractionEnabled(bShowUI);
		return;
	}

	if (!bUIInteractionEnabled && !bGamePaused)
	{
		UpdateCamera(DeltaTime);
	}
}

void AT10PlayerController::SetUIInteractionEnabled(bool bEnabled)
{
	bUIInteractionEnabled = bEnabled;
	SetShowMouseCursor(bEnabled);
	bEnableClickEvents = bEnabled;
	bEnableMouseOverEvents = bEnabled;

	if (bEnabled)
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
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
	GetInputMouseDelta(MouseX, MouseY);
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
	if (AT10GameModeBase* GM = GetWorld()->GetAuthGameMode<AT10GameModeBase>())
	{
		GM->RequestTogglePause();
	}

	OnOptionRequested.Broadcast();
}

void AT10PlayerController::OnToggleSpeedInput()
{
	if (AT10GameModeBase* GM = GetWorld()->GetAuthGameMode<AT10GameModeBase>())
	{
		GM->RequestToggleGameSpeed();
	}
}
