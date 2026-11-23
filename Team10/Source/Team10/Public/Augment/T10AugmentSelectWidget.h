#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Containers/Ticker.h"
#include "Augment/T10AugmentTypes.h"
#include "T10AugmentSelectWidget.generated.h"

class UBorder;
class UButton;
class UTextBlock;
class UOverlay;
class UVerticalBox;

// 증강 선택 화면
UCLASS()
class TEAM10_API UT10AugmentSelectWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

public:
	void SetupOptions(const TArray<FT10AugmentData>& InOptions);
	void FadeIn();
	void FadeOut(FSimpleDelegate OnFinished);

	// 카드를 누르면 호출 (0~2)
	UFUNCTION(BlueprintCallable, Category = "T10|Augment")
	void SelectOption(int32 OptionIndex);

	// WBP 디자인용: "[날씨] 보유 1/3 · 선택 시 x1.2"
	UFUNCTION(BlueprintPure, Category = "T10|Augment")
	FText GetOptionGroupInfo(const FT10AugmentData& Option) const;

	// WBP 디자인용: 그룹 한글 이름 (날씨, 마력 획득 등)
	UFUNCTION(BlueprintPure, Category = "T10|Augment")
	static FText GetGroupName(ET10AugmentGroup Group);

	// WBP 디자인용: 그룹 카드 색
	UFUNCTION(BlueprintPure, Category = "T10|Augment")
	static FLinearColor GetGroupColor(ET10AugmentGroup Group);

protected:
	// WBP에서 선택지 표시를 직접 구현할 때 사용
	UFUNCTION(BlueprintImplementableEvent, Category = "T10|Augment")
	void OnOptionsUpdated(const TArray<FT10AugmentData>& InOptions);

private:
	void BuildSelectionLayout();
	void RefreshOption(int32 OptionIndex);

	UFUNCTION()
	void HandleRefresh0Clicked();
	UFUNCTION()
	void HandleRefresh1Clicked();
	UFUNCTION()
	void HandleRefresh2Clicked();
	void FadeTo(float TargetOpacity, float Duration, FSimpleDelegate OnFinished, float Delay = 0.0f);
	UTextBlock* CreateText(const FText& InText, int32 FontSize, const FLinearColor& Color);

	FTSTicker::FDelegateHandle FadeTicker;
	int32 SelectedOption = INDEX_NONE;

	struct FCardAnimation
	{
		float RevealTime = 1.0f;
		float RefreshFadeTime = -1.0f;
		bool bReissue = false;
	};

	TArray<FCardAnimation> CardAnimations;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> CardTransitions;

	UPROPERTY()
	TArray<TObjectPtr<UOverlay>> CardVisuals;

	UPROPERTY()
	TArray<TObjectPtr<UOverlay>> CardGlows;

	UFUNCTION()
	void HandleOption0Clicked();

	UFUNCTION()
	void HandleOption1Clicked();

	UFUNCTION()
	void HandleOption2Clicked();

	UPROPERTY()
	TArray<TObjectPtr<UButton>> OptionButtons;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> RefreshButtons;

	UPROPERTY()
	TArray<TObjectPtr<UVerticalBox>> OptionColumns;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> GroupTexts;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> NameTexts;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> DescriptionTexts;

};
