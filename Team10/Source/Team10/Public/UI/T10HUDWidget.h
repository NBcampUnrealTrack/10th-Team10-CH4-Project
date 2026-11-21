#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameMode/T10GamePhase.h"
#include "DataTable/T10TimeOfDayData.h"
#include "T10HUDWidget.generated.h"

class ATowerBase;
class ATargetPoint;
class AT10GameModeBase;
class AT10GameStateBase;
class UT10RoundWidget;
class UButton;
class UImage;
class UNativeWidgetHost;
class UPrimitiveComponent;
class UEditableText;
class UProgressBar;
class UUserWidget;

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
	TObjectPtr<UButton> Build_Button;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEditableText> Wave;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEditableText> Time;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEditableText> Gold;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> HP_Bar;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEditableText> Mana;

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

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& Event) override;

private:
	UFUNCTION()
	void HandleSummonClicked();

	bool ShowPendingTower(ATowerBase& Tower);
	void ShowResummonButton(ATowerBase& Tower, const FVector2D& ScreenPosition);
	void HideResummonButton();
	bool IsPointerOverResummonButton(const FVector2D& ScreenPosition) const;
	FReply BeginTowerDrag(ATowerBase& Tower, const FVector2D& ScreenPosition);
	bool GetPlacementRay(const FVector2D& ScreenPosition, FVector& RayStart, FVector& RayDirection) const;
	ATowerBase* FindPlacedTower(const FVector& RayStart, const FVector& RayDirection) const;
	const ATargetPoint* FindPlacementPoint(const FVector& RayStart, const FVector& RayDirection) const;
	ATowerBase* FindTowerAtPoint(const FVector& Location, const ATowerBase& Dragged) const;
	void UpdateTowerDrag(const FVector2D& ScreenPosition, bool bDrop);
	void ShowRelocationPreview(ATowerBase& Tower, const FVector& Destination);
	void CancelPlacementDrag();
	void ReleasePlacementMouseCapture();

	UPROPERTY(Transient)
	TObjectPtr<UButton> TowerSlot;

	UPROPERTY(Transient)
	TObjectPtr<UImage> TowerIcon;

	UPROPERTY(Transient)
	TObjectPtr<UNativeWidgetHost> ResummonButtonHost;

	UPROPERTY(Transient)
	TObjectPtr<UPrimitiveComponent> RelocationPreview;

	// Top-left round display ("Round 3 / 30" and the current phase)
	void AddRoundPanel(AT10GameStateBase& GameState);

	UPROPERTY(Transient)
	TObjectPtr<UT10RoundWidget> RoundPanel;

	TWeakObjectPtr<ATowerBase> PendingTower;
	TWeakObjectPtr<ATowerBase> DraggedTower;
	FVector2D PressPosition = FVector2D::ZeroVector;
	bool bHoldingTower = false;
	bool bDraggingTower = false;
};

