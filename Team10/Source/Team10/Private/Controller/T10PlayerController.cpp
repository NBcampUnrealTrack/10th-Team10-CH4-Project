#include "Controller/T10PlayerController.h"
#include "GameMode/T10GameModeBase.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "Engine/LocalPlayer.h"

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

	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);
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