#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameMode/T10GamePhase.h"
#include "DataTable/T10TimeOfDayData.h"
#include "T10HUDWidget.generated.h"

class ATowerBase;
class UButton;
class UImage;
class AT10GameModeBase;
class UUserWidget;
class UButton;

UCLASS()
class TEAM10_API UT10HUDWidget : public UUserWidget
{
	GENERATED_BODY()
	
public:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Pause;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> DoubleSpeed;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Retry;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Build;

	UFUNCTION()
	void OnPhaseChanged(ET10GamePhase NewPhase, ET10GamePhase OldPhase);
	UFUNCTION()
	void OnWaveChanged(int32 CurrentWave, int32 MaxValue);
	UFUNCTION()
	void OnBaseHPChanged(int32 CurrentHP, int32 MaxHP);
	UFUNCTION()
	void OnManaChanged(int32 CurrentMana);
	UFUNCTION()
	void OnRemainingEnemyChanged(int32 RemainingEnemyCount);
	UFUNCTION()
	void OnGameSpeedChanged(float NewSpeed);
	UFUNCTION()
	void OnPausedChanged(bool bNetPaused);
	UFUNCTION()
	void OnTimeOfDayChanged(ET10TimeOfDay NewTimeOfDay);

	UFUNCTION()
	void OnClickedPauseButton();
	UFUNCTION()
	void OnClickedRetryButton();
	UFUNCTION()
	void OnClickedDoubleSpeedButton();
	UFUNCTION()
	void OnClickedBuildButton();

	void NativeConstruct() override;
	void NativeDestruct() override;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& Event) override;

private:
	UFUNCTION()
	void HandleSummonClicked();

	bool ShowPendingTower(ATowerBase& Tower);
	bool UpdatePlacementPreview(const FVector2D& ScreenPosition);
	void CancelPlacementDrag();

	UPROPERTY(Transient)
	TObjectPtr<UButton> TowerSlot;

	UPROPERTY(Transient)
	TObjectPtr<UImage> TowerIcon;

	TWeakObjectPtr<ATowerBase> PendingTower;
	FVector2D PressPosition = FVector2D::ZeroVector;
	bool bHoldingTower = false;
	bool bDraggingTower = false;
};

