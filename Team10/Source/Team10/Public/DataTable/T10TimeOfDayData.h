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
struct FT10TimeOfDayData : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float TowerAttackSpeedBonus = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float TowerAttackSpeedBonusDuration = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EnemyHPBonus = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float EnemyMoveSpeedBonus = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float KillManaBonus = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ResummonDowngradeDelta = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ResummonKeepDelta = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ResummonSuccessDelta = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ResummonGreateSuccessDelta = 0;
};