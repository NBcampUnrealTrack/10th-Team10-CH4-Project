#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameMode/T10GamePhase.h"
#include "T10RoundWidget.generated.h"

class AT10GameStateBase;
class UBorder;
class UTextBlock;

// 현재 라운드와 진행 상태를 보여 주는 상자 (HUD 왼쪽 위에 붙음)
UCLASS()
class TEAM10_API UT10RoundWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

public:
	void Bind(AT10GameStateBase* InGameState);

private:
	UFUNCTION()
	void HandleWaveChanged(int32 CurrentWave, int32 MaxWave);

	UFUNCTION()
	void HandlePhaseChanged(ET10GamePhase NewPhase, ET10GamePhase OldPhase);

	void BuildLayout();
	void RefreshPhase(ET10GamePhase Phase);
	UTextBlock* CreateText(int32 FontSize, const FLinearColor& Color);

	UPROPERTY()
	TObjectPtr<UBorder> Panel;

	UPROPERTY()
	TObjectPtr<UTextBlock> RoundText;

	UPROPERTY()
	TObjectPtr<UTextBlock> PhaseText;

	TWeakObjectPtr<AT10GameStateBase> GameState;

	// 라운드가 바뀔 때 살짝 커졌다 돌아오는 연출
	float PopElapsed = 1.0f;
	static constexpr float PopTime = 0.35f;
};
