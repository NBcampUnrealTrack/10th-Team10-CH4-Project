#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "T10TimeOfDayData.generated.h"

UENUM(BlueprintType)
enum class ET10TimeOfDay : uint8
{
	None UMETA(DisplayName = "None"),
	Morning UMETA(DisplayName = "Morning"),
	Afternoon UMETA(DisplayName = "Afternoon"),
	Dawn UMETA(DisplayName = "Dawn")
};

USTRUCT(BlueprintType)
struct T10TimeOfDayData : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Description;

	UPROPERTY(EditAnywhere, BluepinrReadOnly)
	float TowerAttackSpeedBonus = 0.0f;

	UPROPERTY(EditAnywhere, BluepinrReadOnly)
	float TowerAttackSpeedBonusDuration = 0.0f;

	UPROPERTY(EditAnywhere, BluepinrReadOnly)
	float EnemyHPBonus = 0.0f;

	UPROPERTY(EditAnywhere, BluepinrReadOnly)
	float EnemyMoveSpeedBonus = 0.0f;

	UPROPERTY(EditAnywhere, BluepinrReadOnly)
	float KillManaBonus = 0.0f;

	UPROPERTY(EditAnywhere, BluepinrReadOnly)
	int32 ResummonDowngradeDelta = 0;

	UPROPERTY(EditAnywhere, BluepinrReadOnly)
	int32 ResummonKeepDelta = 0;

	UPROPERTY(EditAnywhere, BluepinrReadOnly)
	int32 ResummonSuccessDelta = 0;

	UPROPERTY(EditAnywhere, BluepinrReadOnly)
	int32 ResummonGreateSuccessDelta = 0;
};