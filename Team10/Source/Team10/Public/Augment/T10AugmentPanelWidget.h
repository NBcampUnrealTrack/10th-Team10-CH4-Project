#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Augment/T10AugmentTypes.h"
#include "T10AugmentPanelWidget.generated.h"

class UVerticalBox;
class UTextBlock;
class UImage;

UCLASS()
class TEAM10_API UT10AugmentPanelWidget : public UUserWidget
{
	GENERATED_BODY()
	
protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	// 슬롯 색 (WBP에서 조정 가능)
	UPROPERTY(EditAnywhere, Category = "T10|Augment")
	FLinearColor BronzeColor = FLinearColor(0.80f, 0.50f, 0.20f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "T10|Augment")
	FLinearColor SilverColor = FLinearColor(0.75f, 0.75f, 0.78f, 1.0f);

	UPROPERTY(EditAnywhere, Category = "T10|Augment")
	FLinearColor GoldColor = FLinearColor(1.0f, 0.84f, 0.0f, 1.0f);

private:
	UFUNCTION()
	void HandleAugmentAcquired(const FT10AugmentData& Augment, int32 GroupCount);

	void RefreshTimeOfDay();
	void RefreshAugmentSlots();
	FLinearColor GetTierColor(int32 OwnedCount) const;

	// 시간대
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TimeOfDayName;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TimeOfDayDescription;

	// 증강 슬롯 (WBP에 같은 이름으로 배치)
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> AugmentSlot0;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> AugmentSlot1;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> AugmentSlot2;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> AugmentLabel0;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> AugmentLabel1;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> AugmentLabel2;
};
