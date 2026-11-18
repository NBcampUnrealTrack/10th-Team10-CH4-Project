#include "TowerSummoner.h"

#include "Augment/T10AugmentSubsystem.h"
#include "TowerBase.h"
#include "Engine/World.h"
#include "Templates/UnrealTemplate.h"

namespace
{
    bool IsUsableTowerClass(const TSubclassOf<ATowerBase>& TowerClass)
    {
        return IsValid(TowerClass.Get()) &&
            !TowerClass->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists);
    }
}

ATowerSummoner::ATowerSummoner()
{
    PrimaryActorTick.bCanEverTick = false;
}

TArray<TSubclassOf<ATowerBase>> ATowerSummoner::GetUsableClasses(
    const TArray<TSubclassOf<ATowerBase>>& Pool)
{
    TArray<TSubclassOf<ATowerBase>> Classes;
    for (const TSubclassOf<ATowerBase>& TowerClass : Pool)
    {
        if (IsUsableTowerClass(TowerClass))
        {
            Classes.AddUnique(TowerClass);
        }
    }
    return Classes;
}

ATowerBase* ATowerSummoner::GetPendingTower() const
{
    ATowerBase* Tower = PendingTower.Get();
    return IsValid(Tower) && !Tower->IsActorBeingDestroyed() && !Tower->IsPlaced() ? Tower : nullptr;
}

bool ATowerSummoner::CanSummon() const
{
    return !bSummoning && !IsActorBeingDestroyed() && GetPendingTower() == nullptr &&
        NormalTowers.ContainsByPredicate(IsUsableTowerClass) &&
        RareTowers.ContainsByPredicate(IsUsableTowerClass) &&
        EpicTowers.ContainsByPredicate(IsUsableTowerClass) &&
        LegendaryTowers.ContainsByPredicate(IsUsableTowerClass);
}

ATowerBase* ATowerSummoner::SummonTower(const FTransform& SpawnTransform)
{
    if (!GetWorld() || !CanSummon() || !SpawnTransform.IsValid())
    {
        return nullptr;
    }

    // Also block reentrant requests from a tower's construction script or BeginPlay.
    TGuardValue<bool> SummoningGuard(bSummoning, true);
    const UT10AugmentSubsystem* Augments = GetWorld()->GetSubsystem<UT10AugmentSubsystem>();
    const int32 Star = (Augments ? Augments : GetDefault<UT10AugmentSubsystem>())->RollSummonStar();
    ETowerSummonRarity Rarity;
    const TArray<TSubclassOf<ATowerBase>>* Pool;
    if (Star == 1)
    {
        Rarity = ETowerSummonRarity::Normal;
        Pool = &NormalTowers;
    }
    else if (Star == 2)
    {
        Rarity = ETowerSummonRarity::Rare;
        Pool = &RareTowers;
    }
    else if (Star == 3)
    {
        Rarity = ETowerSummonRarity::Epic;
        Pool = &EpicTowers;
    }
    else
    {
        Rarity = ETowerSummonRarity::Legendary;
        Pool = &LegendaryTowers;
    }

    const TArray<TSubclassOf<ATowerBase>> Classes = GetUsableClasses(*Pool);
    const TSubclassOf<ATowerBase> TowerClass = Classes[FMath::RandRange(0, Classes.Num() - 1)];
    ATowerBase* Tower = GetWorld()->SpawnActor<ATowerBase>(
        TowerClass, SpawnTransform, FActorSpawnParameters());
    if (!IsValid(Tower) || Tower->IsActorBeingDestroyed())
    {
        return nullptr;
    }

    if (Tower->IsPlaced())
    {
        UE_LOG(LogTemp, Warning, TEXT("Summon failed: %s must have Start Placed disabled."),
            *TowerClass->GetName());
        Tower->Destroy();
        return nullptr;
    }

    PendingTower = Tower;
    LastSummonedRarity = Rarity;
    return Tower;
}
