#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "T10StageWidget.generated.h"

UCLASS()
class TEAM10_API UT10StageWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION()
	void OnStageOneClicked();
};
