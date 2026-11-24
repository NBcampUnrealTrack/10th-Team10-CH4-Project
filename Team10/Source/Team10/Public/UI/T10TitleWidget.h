#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "T10TitleWidget.generated.h"

class UUserWidget;
class UButton;
class UTexture2D;
class UVerticalBox;
class UOverlay;
class USlider;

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
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	UFUNCTION()
	void SetTitleMusicVolume(float Value);

	UFUNCTION()
	void SetTitleEffectsVolume(float Value);

	UFUNCTION()
	void ConfirmTitleExit();

	UPROPERTY()
	TObjectPtr<UOverlay> TitleQuitPrompt;

	UPROPERTY()
	TObjectPtr<USlider> TitleMusicVolume;

	UPROPERTY(Transient)
	TObjectPtr<USlider> TitleEffectsVolume;

	UPROPERTY()
	TObjectPtr<UTexture2D> BackgroundArt;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> TitleMenu;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> OptionsMenu;
};
