#pragma once

#include "CoreMinimal.h"
#include "Augment/T10AugmentTypes.h"
#include "Blueprint/UserWidget.h"
#include "DataTable/T10TimeOfDayData.h"
#include "GameMode/T10GamePhase.h"
#include "T10HUDWidget.generated.h"

class ATowerBase;
class ATargetPoint;
class AT10GameModeBase;
class UButton;
class UCanvasPanel;
class UImage;
class UNativeWidgetHost;
class UPrimitiveComponent;
class UEditableText;
class UProgressBar;
class UTexture2D;
class UTextBlock;
class UVerticalBox;
class UWidget;
class UWidgetSwitcher;
class UUserWidget;

UCLASS()
class TEAM10_API UT10HUDWidget : public UUserWidget
{
	GENERATED_BODY()
	
public:
	UT10HUDWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Pause;
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> DoubleSpeed;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> GameSpeedLabel;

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

	UFUNCTION()
	void OnPhaseChanged(ET10GamePhase NewPhase, ET10GamePhase OldPhase);
	UFUNCTION()
	void OnBaseHPChanged(int32 CurrentHP, int32 MaxHP);
	UFUNCTION()
	void OnWaveChanged(int32 CurrentWave, int32 MaxWave);
	UFUNCTION()
	void OnManaChanged(int32 CurrentMana);
	UFUNCTION()
	void OnRemainingEnemyChanged(int32 RemainingEnemyCount);
	UFUNCTION()
	void OnGameSpeedChanged(float NewSpeed);
	UFUNCTION()
	void OnPausedChanged(bool bNetPaused);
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
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& Event) override;

private:
	UFUNCTION()
	void HandleSummonClicked();

	UFUNCTION()
	void ToggleHUDSettings();

	UFUNCTION()
	void ToggleHUDHelp();

	void BuildHUDHelp(UCanvasPanel& Canvas);
	bool bHelpPausedGame = false;

	UPROPERTY()
	TObjectPtr<UWidget> HelpPanel;

	UPROPERTY()
	TObjectPtr<UTexture2D> HelpIllustration;

	UFUNCTION()
	void SetHUDMusicVolume(float Value);

	UFUNCTION()
	void SetHUDEffectsVolume(float Value);

	UFUNCTION()
	void ReturnFromHUDSettings();

	UFUNCTION()
	void QuitFromHUDSettings();

	UFUNCTION()
	void HandleHUDBack();

	UFUNCTION()
	void CancelHUDQuit();

	UFUNCTION()
	void ConfirmHUDQuit();

	UPROPERTY()
	TObjectPtr<UWidget> HUDQuitPrompt;

	bool bSettingsPausedGame = false;

	UFUNCTION()
	void ToggleOwnedAugments();

	UFUNCTION()
	void OnHUDWeatherChanged(ET10TimeOfDay TimeOfDay);

	UFUNCTION()
	void OnHUDAugmentAcquired(const FT10AugmentData& Augment, int32 GroupCount);

	UFUNCTION()
	void ShowOwnedAugment(int32 Index);

	void BuildCombatLayout();
	void ShowResultPanel(ET10GamePhase Phase);
	bool bResultLeaving = false;
	void FadeResultToBlack(TFunction<void()> OnFinished);

	UFUNCTION()
	void HandleResultRetry();

	UFUNCTION()
	void HandleResultMainMenu();

	UFUNCTION()
	void HandleResultQuit();

	UPROPERTY(Transient)
	TObjectPtr<class UOverlay> ResultPanel;

	UPROPERTY()
	TObjectPtr<UTexture2D> ResultVictoryArt;

	UPROPERTY()
	TObjectPtr<UTexture2D> ResultDefeatArt;
	void BuildStatusRail(UCanvasPanel& Canvas);
	void RefreshOwnedAugments();
	void SetPendingTowerIndicator(bool bOccupied);
	int32 PaintTowerRange(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 LayerId) const;
	TWeakObjectPtr<ATowerBase> RangePreviewTower;
	bool SetTowerPortrait(UImage& Image, const ATowerBase& Tower) const;
	UTexture2D* FindTowerPortrait(const ATowerBase& Tower) const;
	bool ShowPendingTower(ATowerBase& Tower);
	void ShowTowerInfo(ATowerBase& Tower);
	void HideTowerInfo();
	bool IsPointerOverTowerInfo(const FVector2D& ScreenPosition) const;
	bool IsPointerOverHUDControl(const FVector2D& ScreenPosition) const;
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
	TObjectPtr<UTextBlock> HealthLabel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RoundLabel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EnemyCountLabel;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ManaLabel;
	UPROPERTY(Transient)
	TObjectPtr<UWidgetSwitcher> PauseIcon;
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PendingCountLabel;
	UPROPERTY(Transient)
	TObjectPtr<UButton> SettingsButton;
	UPROPERTY(Transient)
	TObjectPtr<UWidget> SettingsPanel;

	UPROPERTY()
	TObjectPtr<class USlider> HUDMusicVolume;

	UPROPERTY(Transient)
	TObjectPtr<class USlider> HUDEffectsVolume;

	UPROPERTY(Transient)
	TObjectPtr<UNativeWidgetHost> TowerInfoHost;

	UPROPERTY()
	TMap<ET10TimeOfDay, TObjectPtr<UTexture2D>> WeatherTextures;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> StatusRail;

	UPROPERTY()
	TObjectPtr<UTexture2D> AugmentCardTexture;

	UPROPERTY(Transient)
	TObjectPtr<UImage> WeatherIcon;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> AugmentPopup;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> OwnedAugmentList;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> OwnedAugmentDetail;

	UPROPERTY()
	TObjectPtr<UTexture2D> TowerSellTexture;

	UPROPERTY()
	TObjectPtr<UTexture2D> TowerResummonTexture;

	UPROPERTY()
	TObjectPtr<UTexture2D> TowerPanelTexture;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UTexture2D>> TowerPortraits;

	UPROPERTY(Transient)
	TObjectPtr<UPrimitiveComponent> RelocationPreview;

	TWeakObjectPtr<ATowerBase> PendingTower;
	TWeakObjectPtr<ATowerBase> DraggedTower;
	UPROPERTY(Transient)
	TObjectPtr<UImage> DragTowerPortrait;

	FVector2D DragScreenPosition = FVector2D::ZeroVector;
	FVector2D PressPosition = FVector2D::ZeroVector;
	bool bHoldingTower = false;
	bool bDraggingTower = false;
};

