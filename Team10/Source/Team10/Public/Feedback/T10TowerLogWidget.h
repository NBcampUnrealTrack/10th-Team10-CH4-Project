#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "T10TowerLogWidget.generated.h"

class UBorder;
class UVerticalBox;

// 화면 상단에 소환·배치 기록을 잠깐 보여 주는 로그
// WBP_TowerLog를 만들면 OnLogAdded로 직접 꾸밀 수 있고, 없으면 코드로 만든 임시 화면 사용
UCLASS()
class TEAM10_API UT10TowerLogWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

public:
	UFUNCTION(BlueprintCallable, Category = "T10|Feedback")
	void AddLog(const FText& Message, FLinearColor Color);

protected:
	// WBP에서 로그 표시를 직접 구현할 때 사용
	UFUNCTION(BlueprintImplementableEvent, Category = "T10|Feedback")
	void OnLogAdded(const FText& Message, FLinearColor Color);

private:
	struct FLogEntry
	{
		TObjectPtr<UBorder> Border;
		float Age = 0.0f;
	};

	void BuildTempLayout();

	UPROPERTY()
	TObjectPtr<UVerticalBox> LogBox;

	TArray<FLogEntry> Entries;

	static constexpr int32 MaxEntries = 5;
	static constexpr float EntryLifeTime = 4.0f;
	static constexpr float FadeOutTime = 0.6f;
	static constexpr float PopTime = 0.15f;
};
