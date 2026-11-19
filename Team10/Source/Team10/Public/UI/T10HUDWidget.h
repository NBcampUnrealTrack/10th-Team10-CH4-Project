#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "T10HUDWidget.generated.h"

class ATowerBase;
class ATargetPoint;
class UButton;
class UImage;
class UNativeWidgetHost;
class UPaperSpriteComponent;

UCLASS()
class TEAM10_API UT10HUDWidget : public UUserWidget
{
	GENERATED_BODY()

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

	UPROPERTY(Transient)
	TObjectPtr<UButton> TowerSlot;

	UPROPERTY(Transient)
	TObjectPtr<UImage> TowerIcon;

	UPROPERTY(Transient)
	TObjectPtr<UNativeWidgetHost> ResummonButtonHost;

	UPROPERTY(Transient)
	TObjectPtr<UPaperSpriteComponent> RelocationPreview;

	TWeakObjectPtr<ATowerBase> PendingTower;
	TWeakObjectPtr<ATowerBase> DraggedTower;
	FVector2D PressPosition = FVector2D::ZeroVector;
	bool bHoldingTower = false;
	bool bDraggingTower = false;
};
