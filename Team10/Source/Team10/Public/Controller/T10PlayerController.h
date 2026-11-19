#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "T10PlayerController.generated.h"

class UInputMappingContext;
class UInputAction;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FT10OnOptionRequested);

UCLASS()
class TEAM10_API AT10PlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:

	AT10PlayerController();
protected:

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PostProcessInput(float DeltaTime, bool bGamePaused) override;

#pragma region Delegate

public:

	UPROPERTY(BlueprintAssignable, Category = "T10|Event")
	FT10OnOptionRequested OnOptionRequested;
#pragma endregion

#pragma region Input

private:
	void SetUIInteractionEnabled(bool bEnabled);
	void UpdateCamera(float DeltaTime);
	void OnPauseInput();
	void OnOptionsInput();
	void OnToggleSpeedInput();
	
	UPROPERTY(EditDefaultsOnly, Category = "T10|Input")
	TObjectPtr<UInputMappingContext> DefaultMappingCoontext;

	UPROPERTY(EditDefaultsOnly, Category = "T10|Input")
	TObjectPtr<UInputAction> PauseAction;

	UPROPERTY(EditDefaultsOnly, Category = "T10|Input")
	TObjectPtr<UInputAction> OptionsAction;

	UPROPERTY(EditDefaultsOnly, Category = "T10|Input")
	TObjectPtr<UInputAction> ToggleSpeedAction;

	UPROPERTY(EditDefaultsOnly, Category = "T10|Camera", meta = (ClampMin = "0.0"))
	float CameraMoveSpeed = 1800.0f;

	UPROPERTY(EditDefaultsOnly, Category = "T10|Camera", meta = (ClampMin = "0.0"))
	float CameraLookSensitivity = 0.19f;

	bool bUIInteractionEnabled = false;
#pragma endregion

};
