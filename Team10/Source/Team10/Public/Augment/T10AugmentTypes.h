#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "T10AugmentTypes.generated.h"

namespace T10Augment
{
	// 한 번에 보여 주는 선택지 수
	constexpr int32 OptionCount = 3;

	// 보유 그룹 증강을 선택지 1칸에 넣을 확률
	constexpr float OwnedGroupOptionChance = 0.5f;

	// 마력 이자 최대 지급량
	constexpr int32 ManaInterestMax = 50;

	// 날씨 증강 주기 (초)
	constexpr float ShowerTickInterval = 0.5f;
	constexpr float ShowerSlowDuration = 1.0f;
	constexpr float LightningInterval = 10.0f;
	constexpr float HeatWaveInterval = 1.0f;

	// UI 담당이 만든 증강 선택 WBP 위치 (없으면 코드로 만든 임시 화면 사용)
	inline const TCHAR* SelectWidgetClassPath = TEXT("/Game/Team10/UI/WBP_AugmentSelect.WBP_AugmentSelect_C");

	// 소환 기본 확률 (%), TowerSummoner와 같은 값
	constexpr float SummonBaseStar1 = 60.0f;
	constexpr float SummonBaseStar2 = 28.0f;
	constexpr float SummonBaseStar3 = 10.0f;
	constexpr float SummonBaseStar4 = 2.0f;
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
	None				UMETA(DisplayName = "None"),

	// 날씨
	EnemySlow			UMETA(DisplayName = "Enemy Slow"),
	Lightning			UMETA(DisplayName = "Lightning"),
	HeatWave			UMETA(DisplayName = "Heat Wave"),

	// 마력 획득
	KillMana			UMETA(DisplayName = "Kill Mana"),
	WaveReward			UMETA(DisplayName = "Wave Reward"),
	ManaInterest		UMETA(DisplayName = "Mana Interest"),

	// 타워
	TowerDamage			UMETA(DisplayName = "Tower Damage"),
	TowerAttackSpeed	UMETA(DisplayName = "Tower Attack Speed"),
	TowerRange			UMETA(DisplayName = "Tower Range"),

	// 뽑기 확률
	SummonStar2Chance	UMETA(DisplayName = "Summon Star2 Chance"),
	SummonStar3Chance	UMETA(DisplayName = "Summon Star3 Chance"),
	SummonStar4Chance	UMETA(DisplayName = "Summon Star4 Chance"),

	// 재소환
	ResummonSafety		UMETA(DisplayName = "Resummon Safety"),
	ResummonCost		UMETA(DisplayName = "Resummon Cost"),
	ResummonJackpot		UMETA(DisplayName = "Resummon Jackpot"),

	// 본진 수호
	BaseMaxHP			UMETA(DisplayName = "Base Max HP"),
	BaseRepair			UMETA(DisplayName = "Base Repair"),
	BaseDamageReduction	UMETA(DisplayName = "Base Damage Reduction")
};

namespace T10Augment
{
	// 같은 그룹 보유 수에 따른 배율 (1개 1.0, 2개 1.2, 3개 1.5)
	inline float GetSetMultiplier(int32 OwnedCount)
	{
		if (OwnedCount >= 3)
		{
			return 1.5f;
		}
		if (OwnedCount == 2)
		{
			return 1.2f;
		}
		return 1.0f;
	}

	inline FText GetGroupDisplayName(ET10AugmentGroup Group)
	{
		switch (Group)
		{
		case ET10AugmentGroup::Weather:		return FText::FromString(TEXT("날씨"));
		case ET10AugmentGroup::Mana:		return FText::FromString(TEXT("마력 획득"));
		case ET10AugmentGroup::Tower:		return FText::FromString(TEXT("타워"));
		case ET10AugmentGroup::Summon:		return FText::FromString(TEXT("뽑기 확률"));
		case ET10AugmentGroup::Resummon:	return FText::FromString(TEXT("재소환"));
		case ET10AugmentGroup::Base:		return FText::FromString(TEXT("본진 수호"));
		default:							return FText::GetEmpty();
		}
	}

	// 카드 배경용 밝은 색 (검은 글씨가 잘 보이도록)
	inline FLinearColor GetGroupColor(ET10AugmentGroup Group)
	{
		switch (Group)
		{
		case ET10AugmentGroup::Weather:		return FLinearColor(0.55f, 0.75f, 1.0f);
		case ET10AugmentGroup::Mana:		return FLinearColor(1.0f, 0.85f, 0.4f);
		case ET10AugmentGroup::Tower:		return FLinearColor(1.0f, 0.6f, 0.55f);
		case ET10AugmentGroup::Summon:		return FLinearColor(0.8f, 0.65f, 1.0f);
		case ET10AugmentGroup::Resummon:	return FLinearColor(0.6f, 0.9f, 0.6f);
		case ET10AugmentGroup::Base:		return FLinearColor(0.85f, 0.75f, 0.6f);
		default:							return FLinearColor::White;
		}
	}
}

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

	// 0.15 = 15%, 낙뢰는 3.0 = 타워 평균 공격력의 300%
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Value = 0.0f;
};

// 소환 등급별 확률 (%), 합계 100
USTRUCT(BlueprintType)
struct FT10SummonRates
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Star1 = T10Augment::SummonBaseStar1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Star2 = T10Augment::SummonBaseStar2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Star3 = T10Augment::SummonBaseStar3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Star4 = T10Augment::SummonBaseStar4;
};

// 재소환 결과별 확률 (%), 합계 100
USTRUCT(BlueprintType)
struct FT10ResummonRates
{
	GENERATED_BODY()

	// 등급 하락
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Down = 0.0f;

	// 등급 유지
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Keep = 0.0f;

	// 1등급 상승
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Success = 0.0f;

	// 2등급 이상 상승
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Jackpot = 0.0f;
};
