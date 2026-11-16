#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "T10AugmentTypes.generated.h"

namespace T10Augment
{
	// 한 번에 보여 주는 선택지 수
	constexpr int32 OptionCount = 3;
}

UENUM(BlueprintType)
enum class ET10AugmentGroup : uint8
{
	None		UMETA(DisplayName = "None"),
	Weather		UMETA(DisplayName = "Weather"),
	Mana		UMETA(DisplayName = "Mana"),
	Tower		UMETA(DisplayName = "Tower"),
	Summon		UMETA(DisplayName = "Summon"),
	Resummon	UMETA(DisplayName = "Resummon"),
	Base		UMETA(DisplayName = "Base")
};

UENUM(BlueprintType)
enum class ET10AugmentEffect : uint8
{
	None		UMETA(DisplayName = "None"),
	TowerDamage	UMETA(DisplayName = "Tower Damage"),
	KillMana	UMETA(DisplayName = "Kill Mana"),
	BaseMaxHP	UMETA(DisplayName = "Base Max HP")
};

USTRUCT(BlueprintType)
struct FT10AugmentData : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName AugmentId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ET10AugmentGroup Group = ET10AugmentGroup::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ET10AugmentEffect Effect = ET10AugmentEffect::None;

	// 0.15 = 15%
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Value = 0.0f;
};
