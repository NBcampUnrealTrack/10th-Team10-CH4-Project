#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "T10SummonFlashWidget.generated.h"

class UImage;
class UTextBlock;

// 소환 버튼 위에 잠깐 번쩍이는 등급 색 빛 (등급이 높을수록 크고 고리가 많다)
UCLASS()
class TEAM10_API UT10SummonFlashWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

public:
	void Setup(int32 InStar, const FLinearColor& InColor);

private:
	UImage* CreateCircle(bool bOutline);
	static void SetCircleColor(UImage* Circle, bool bOutline, const FLinearColor& InColor);

	// 밝은 배경 위에서도 색이 보이도록 깔아 두는 어두운 원
	UPROPERTY()
	TObjectPtr<UImage> Backdrop;

	UPROPERTY()
	TObjectPtr<UImage> Glow;

	// 가운데 진한 색 원
	UPROPERTY()
	TObjectPtr<UImage> Core;

	UPROPERTY()
	TArray<TObjectPtr<UImage>> Rings;

	UPROPERTY()
	TObjectPtr<UTextBlock> StarText;

	int32 Star = 1;
	FLinearColor Color = FLinearColor::White;
	float Duration = 0.6f;
	float Elapsed = 0.0f;

	static constexpr int32 MaxRings = 3;
	static constexpr float RingDelay = 0.15f;
};
