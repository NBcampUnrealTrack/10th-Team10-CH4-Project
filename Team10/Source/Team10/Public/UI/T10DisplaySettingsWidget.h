#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/ComboBoxString.h"
#include "Types/SlateEnums.h"
#include "T10DisplaySettingsWidget.generated.h"

UCLASS()
class UT10DisplayOptionPicker : public UComboBoxString
{
	GENERATED_BODY()

public:
	UT10DisplayOptionPicker(const FObjectInitializer& ObjectInitializer);
};

UCLASS()
class UT10DisplaySettingsWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION()
	void ApplyDisplaySettings();

	UFUNCTION()
	void OnDisplayModeChanged(FString Item, ESelectInfo::Type SelectionType);

	UFUNCTION()
	UWidget* MakeDisplayOption(FString Item);

	UPROPERTY()
	TObjectPtr<UComboBoxString> DisplayModeSelect;

	UPROPERTY()
	TObjectPtr<UComboBoxString> ResolutionSelect;

	TArray<FIntPoint> DisplayResolutions;
};
