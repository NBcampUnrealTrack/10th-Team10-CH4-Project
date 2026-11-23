#include "Enemy.h"

#include "Engine/World.h"
#include "GameMode/T10GameModeBase.h"

namespace
{
    const TCHAR* const DragonSummons[] = {
        TEXT("/Game/Enemy/BP/King_Skeleton.King_Skeleton_C"),
        TEXT("/Game/Enemy/BP/King_Wolf.King_Wolf_C"),
        TEXT("/Game/Enemy/BP/King_Orc.King_Orc_C"),
        TEXT("/Game/Enemy/BP/King_Slime.King_Slime_C"),
    };
}

int32 AEnemy::GetTierBaseDamage() const
{
    for (const UClass* Class = GetClass(); Class && Class != AEnemy::StaticClass(); Class = Class->GetSuperClass())
    {
        const FString Name = Class->GetName();
        if (Name.StartsWith(TEXT("Boss_")))
        {
            return 40;
        }
        if (Name.StartsWith(TEXT("King_")))
        {
            return 20;
        }
        if (Name.StartsWith(TEXT("Elite_")))
        {
            return 10;
        }
        const FName ClassName = Class->GetFName();
        if (ClassName == TEXT("Wolf_C") || ClassName == TEXT("Orc_C") ||
            ClassName == TEXT("Slime_C") || ClassName == TEXT("Skeleton_C"))
        {
            return 5;
        }
    }
    return BaseDamage;
}

AEnemy::ECombatTrait AEnemy::FindCombatTrait(const UClass* EnemyClass)
{
    static const TMap<FName, ECombatTrait> Traits = {
        {TEXT("King_Wolf_C"), ECombatTrait::WolfKing},
        {TEXT("King_Orc_C"), ECombatTrait::OrcKing},
        {TEXT("Boss_Dragon_C"), ECombatTrait::Dragon},
        {TEXT("Boss_Griffin_C"), ECombatTrait::Griffin},
    };
    for (const UClass* Class = EnemyClass; Class; Class = Class->GetSuperClass())
    {
        if (const ECombatTrait* Trait = Traits.Find(Class->GetFName()))
        {
            return *Trait;
        }
    }
    return ECombatTrait::None;
}

int32 AEnemy::GetBossSummonCount(const UClass* EnemyClass)
{
    return FindCombatTrait(EnemyClass) == ECombatTrait::Dragon
        ? UE_ARRAY_COUNT(DragonSummons) - 1 + GetSlimeFamilySize(3)
        : 0;
}

float AEnemy::GetMissingHealthRatio() const
{
    return 1.0f - FMath::Clamp(CurrentHp / FMath::Max(1.0f, MaxHp), 0.0f, 1.0f);
}

int32 AEnemy::GetUnresolvedWaveCount() const
{
    if (bSmallSlime)
    {
        return 1;
    }
    if (CombatTrait == ECombatTrait::Dragon)
    {
        constexpr int32 ThresholdCount = UE_ARRAY_COUNT(DragonSummons);
        return DragonThresholdsProcessed < ThresholdCount
            ? ThresholdCount - DragonThresholdsProcessed + GetSlimeFamilySize(3)
            : 1;
    }
    return GetWaveEnemyCount(GetClass());
}

float AEnemy::GetTraitSpeedMultiplier() const
{
    if (CombatTrait == ECombatTrait::WolfKing)
    {
        return 1.0f + GetMissingHealthRatio();
    }
    if (CombatTrait == ECombatTrait::Griffin || CombatTrait == ECombatTrait::Dragon)
    {
        constexpr float ChargeInterval = 5.0f;
        constexpr float ChargeDuration = 1.0f;
        const float Age = GetGameTimeSinceCreation();
        if (Age >= ChargeInterval && FMath::Fmod(Age, ChargeInterval) < ChargeDuration)
        {
            return 4.0f;
        }
    }
    return 1.0f;
}

void AEnemy::SummonDragonKings(AT10GameModeBase& GameMode)
{
    const int32 ThresholdCount = UE_ARRAY_COUNT(DragonSummons);
    const int32 ReachedThresholds = FMath::FloorToInt(GetMissingHealthRatio() * ThresholdCount);
    int32 CountAdjustment = 0;
    while (DragonThresholdsProcessed < ReachedThresholds)
    {
        const int32 Index = DragonThresholdsProcessed++;
        const int32 Reserved = Index == ThresholdCount - 1 ? GetSlimeFamilySize(3) : 1;
        const TSoftClassPtr<AEnemy> KingClass{FSoftObjectPath(DragonSummons[Index])};
        const bool bSpawned = SpawnDescendant(KingClass.LoadSynchronous(), DistanceAlongPath);
        if (bWaveCountReserved)
        {
            CountAdjustment += bSpawned ? 0 : Reserved;
        }
        else
        {
            CountAdjustment += bSpawned ? Reserved : 0;
        }
    }

    if (CountAdjustment > 0 && bWaveCountReserved)
    {
        GameMode.ResolveEnemyKill(0, CountAdjustment);
    }
    else if (CountAdjustment > 0)
    {
        GameMode.NotifyWaveEnemiesScheduled(CountAdjustment);
    }
}
