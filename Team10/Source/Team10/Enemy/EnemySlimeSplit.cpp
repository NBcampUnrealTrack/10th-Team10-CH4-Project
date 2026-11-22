#include "Enemy.h"

#include "Components/SplineComponent.h"
#include "EnemyPath.h"
#include "../EnemySpawner.h"
#include "Engine/World.h"

namespace
{
    constexpr int32 ChildCounts[] = {0, 2, 2, 3};
}

int32 AEnemy::GetSlimeTier(const UClass* EnemyClass)
{
    static const FName Names[] = {NAME_None, TEXT("Slime_C"), TEXT("Elite_Slime_C"), TEXT("King_Slime_C")};
    for (const UClass* Class = EnemyClass; Class; Class = Class->GetSuperClass())
    {
        for (int32 Tier = 1; Tier < UE_ARRAY_COUNT(Names); ++Tier)
        {
            if (Class->GetFName() == Names[Tier])
            {
                return Tier;
            }
        }
    }
    return 0;
}

int32 AEnemy::GetSlimeFamilySize(int32 Tier)
{
    int32 Count = 1;
    for (int32 Level = 1; Level <= Tier; ++Level)
    {
        Count = 1 + ChildCounts[Level] * Count;
    }
    return Count;
}

int32 AEnemy::GetWaveEnemyCount(const UClass* EnemyClass)
{
    return GetSlimeFamilySize(GetSlimeTier(EnemyClass)) + GetBossSummonCount(EnemyClass);
}

int32 AEnemy::SpawnSlimeChildren()
{
    const int32 Tier = bSmallSlime ? 0 : GetSlimeTier(GetClass());
    if (Tier == 0 || !HasAuthority() || !IsValid(Path.Get()) || !IsValid(Path->Spline.Get()))
    {
        return 0;
    }

    const float PathLength = Path->Spline->GetSplineLength();
    if (PathLength <= KINDA_SMALL_NUMBER)
    {
        return 0;
    }
    const float PathSpawnLimit = PathLength - FMath::Min(100.0f, PathLength * 0.2f);
    const float LastSpawnDistance = Path->LimitMovement(DistanceAlongPath, PathSpawnLimit);

    static const TSoftClassPtr<AEnemy> SlimeClass(FSoftObjectPath(TEXT("/Game/Enemy/BP/Slime.Slime_C")));
    static const TSoftClassPtr<AEnemy> EliteClass(FSoftObjectPath(TEXT("/Game/Enemy/BP/Elite_Slime.Elite_Slime_C")));
    UClass* ChildClass = Tier == 3 ? EliteClass.LoadSynchronous() : SlimeClass.LoadSynchronous();
    if (!IsValid(ChildClass))
    {
        return 0;
    }

    const int32 ChildCount = ChildCounts[Tier];
    // Slide the entire formation at either end so clamping never stacks the children.
    const float Span = FMath::Min(LastSpawnDistance, (ChildCount - 1) * 240.0f);
    const float First = FMath::Clamp(DistanceAlongPath - Span * 0.5f, 0.0f, LastSpawnDistance - Span);
    const float Step = ChildCount > 1 ? Span / (ChildCount - 1) : 0.0f;
    int32 Spawned = 0;
    for (int32 Index = 0; Index < ChildCount; ++Index)
    {
        const float Distance = First + Index * Step;
        if (SpawnDescendant(ChildClass, Distance, Tier == 1))
        {
            ++Spawned;
        }
    }
    return Spawned * GetSlimeFamilySize(Tier - 1);
}

bool AEnemy::SpawnDescendant(UClass* ChildClass, float Distance, bool bSmall)
{
    if (!HasAuthority() || !IsValid(ChildClass) || !IsValid(Path.Get()) || !IsValid(Path->Spline.Get()))
    {
        return false;
    }
    const FTransform Transform = Path->Spline->GetTransformAtDistanceAlongSpline(
        Distance, ESplineCoordinateSpace::World, false);
    AEnemySpawner* Spawner = WaveSpawner.Get();
    AEnemy* Child = GetWorld()->SpawnActorDeferred<AEnemy>(
        ChildClass, Transform, Spawner, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!IsValid(Child))
    {
        return false;
    }

    Child->bSmallSlime = bSmall;
    Child->bSplitOffspring = true;
    Child->bWaveCountReserved = true;
    Child->SetPath(Path, Distance);
    Child->PathHeightCorrection = PathHeightCorrection;
    if (Spawner)
    {
        Spawner->TrackEnemy(Child);
    }
    Child->FinishSpawning(Transform);
    return IsValid(Child);
}
