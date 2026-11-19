#include "UI/T10TitleWidget.h"
#include "Components/Button.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Animation/WidgetAnimation.h"
#include "Blueprint/UserWidget.h"

void UT10TitleWidget::OnStartButtonClicked()
{
	UGameplayStatics::OpenLevel(
		GetWorld(),
		FName(TEXT("Stage1")));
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