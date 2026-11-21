#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "T10StageWidget.generated.h"

class UTexture2D;

UCLASS()
class TEAM10_API UT10StageWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UT10StageWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY()
	TObjectPtr<UTexture2D> StageOnePreview;

	UPROPERTY()
	TObjectPtr<UTexture2D> StarIcon;

	UFUNCTION()
	void OnStageOneClicked();
};
