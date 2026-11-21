#include "UI/T10StageWidget.h"
#include "Components/Button.h"
#include "GameInstance/T10GameInstance.h"
#include "Kismet/GameplayStatics.h"

void UT10StageWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (UButton* FirstStage = Cast<UButton>(GetWidgetFromName(TEXT("Stage"))))
	{
		FirstStage->OnClicked.AddUniqueDynamic(this, &UT10StageWidget::OnStageOneClicked);
	}

	// These buttons in WBP_Stage have no corresponding playable levels yet.
	for (const FName ButtonName : {FName(TEXT("Stage2")), FName(TEXT("Stage3")),
		FName(TEXT("Stage4")), FName(TEXT("Stage4_1")), FName(TEXT("Stage4_2"))})
	{
		if (UButton* Button = Cast<UButton>(GetWidgetFromName(ButtonName)))
		{
			Button->SetIsEnabled(false);
		}
	}
}

void UT10StageWidget::OnStageOneClicked()
{
	if (UT10GameInstance* GameInstance = Cast<UT10GameInstance>(UGameplayStatics::GetGameInstance(this)))
	{
		GameInstance->StartStage(TEXT("Stage1"), TEXT("/Game/Team10/Maps/L_Stage1"));
	}
}
