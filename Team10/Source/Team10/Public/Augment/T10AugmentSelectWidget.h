#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Augment/T10AugmentTypes.h"
#include "T10AugmentSelectWidget.generated.h"

class UButton;
class UTextBlock;

// 증강 선택 화면
// WBP로 디자인하지 않으면 임시 레이아웃을 코드로 만든다
UCLASS()
class TEAM10_API UT10AugmentSelectWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

public:
	void SetupOptions(const TArray<FT10AugmentData>& InOptions);

	UFUNCTION(BlueprintCallable, Category = "T10|Augment")
	void SelectOption(int32 OptionIndex);

protected:
	// WBP에서 선택지 표시를 직접 구현할 때 사용
	UFUNCTION(BlueprintImplementableEvent, Category = "T10|Augment")
	void OnOptionsUpdated(const TArray<FT10AugmentData>& InOptions);

private:
	void BuildTempLayout();
	UTextBlock* CreateText(const FText& InText, int32 FontSize, const FLinearColor& Color);

	UFUNCTION()
	void HandleOption0Clicked();

	UFUNCTION()
	void HandleOption1Clicked();

	UFUNCTION()
	void HandleOption2Clicked();

	UPROPERTY()
	TArray<TObjectPtr<UButton>> OptionButtons;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> GroupTexts;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> NameTexts;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> DescriptionTexts;
};
