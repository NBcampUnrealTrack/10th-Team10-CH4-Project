#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "T10HUDWidget.generated.h"

class ATowerBase;
class UButton;
class UImage;

UCLASS()
class TEAM10_API UT10HUDWidget : public UUserWidget
{
	GENERATED_BODY()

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
