#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "T10TitleWidget.generated.h"

class UUserWidget;
class UButton;
class UTexture2D;
class UVerticalBox;

UCLASS()
class TEAM10_API UT10TitleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UT10TitleWidget(const FObjectInitializer& ObjectInitializer);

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

private:
	UFUNCTION()
	void ToggleDisplayMode();

	UPROPERTY()
	TObjectPtr<UTexture2D> BackgroundArt;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> TitleMenu;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> OptionsMenu;
};
