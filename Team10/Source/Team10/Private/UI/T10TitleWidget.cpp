#include "UI/T10TitleWidget.h"
#include "Components/Button.h"
#include "Controller/T10MenuPlayerController.h"
#include "Kismet/KismetSystemLibrary.h"

void UT10TitleWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (Start)
	{
		// The existing title Blueprint binds this button directly to level travel.
		Start->OnClicked.Clear();
		Start->OnClicked.AddDynamic(this, &UT10TitleWidget::OnStartButtonClicked);
	}
}

void UT10TitleWidget::OnStartButtonClicked()
{
	if (AT10MenuPlayerController* MenuController = Cast<AT10MenuPlayerController>(GetOwningPlayer()))
	{
		MenuController->ShowStageWidget();
	}
}

void UT10TitleWidget::OnOptionButtonClicked()
{
}

void UT10TitleWidget::OnExitButtonClicked()
{
	UKismetSystemLibrary::QuitGame(
		GetWorld(),
		nullptr,
		EQuitPreference::Quit,
		false);
}
