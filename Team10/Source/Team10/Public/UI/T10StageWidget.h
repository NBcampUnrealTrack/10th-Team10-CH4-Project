#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "T10StageWidget.generated.h"

class UTexture2D;
class UButton;
class UImage;
class UTextBlock;

UCLASS()
class TEAM10_API UT10StageWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UT10StageWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	UPROPERTY()
	TObjectPtr<UTexture2D> StageOnePreview;

	UPROPERTY()
	TObjectPtr<UTexture2D> StarIcon;

	UPROPERTY()
	TObjectPtr<UTexture2D> StageOneTimeOfDay;

	UPROPERTY()
	TObjectPtr<UTexture2D> SelectionBackground;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> StageButtons;

	UPROPERTY()
	TObjectPtr<UTextBlock> DetailTitle;

	UPROPERTY()
	TObjectPtr<UTextBlock> DetailPlaceholder;

	UPROPERTY()
	TObjectPtr<UImage> DetailImage;

	UPROPERTY()
	TObjectPtr<UButton> ConfirmButton;

	int32 SelectedIndex = INDEX_NONE;

	void SelectStage(int32 Index);

	UFUNCTION()
	void OnStageOneClicked();
	UFUNCTION()
	void OnStageTwoClicked();
	UFUNCTION()
	void OnStageThreeClicked();
	UFUNCTION()
	void OnStageFourClicked();
	UFUNCTION()
	void OnStageFiveClicked();
	UFUNCTION()
	void OnStageSixClicked();
	UFUNCTION()
	void ConfirmStage();

	UFUNCTION()
	void ReturnToTitle();
};
