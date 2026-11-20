#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "T10TitleWidget.generated.h"

class UUserWidget;
class UButton;

UCLASS()
class TEAM10_API UT10TitleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Start;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Option;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Exit;

	UFUNCTION()
	void OnStartButtonClicked();

	UFUNCTION()
	void OnOptionButtonClicked();

	UFUNCTION()
	void OnExitButtonClicked();

protected:
	virtual void NativeOnInitialized() override;
};
