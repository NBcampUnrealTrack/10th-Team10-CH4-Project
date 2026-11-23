#include "TowerSummoner.h"

#include "Augment/T10AugmentSubsystem.h"
#include "Feedback/T10TowerFeedbackSubsystem.h"
#include "GameState/T10GameStateBase.h"
#include "TowerBase.h"
#include "Engine/World.h"
#include "Templates/UnrealTemplate.h"

namespace
{
    constexpr int32 LowestTowerStar = 1;
    constexpr int32 HighestTowerStar = 4;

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

void ATowerSummoner::PrecacheLegendaryVisuals(AActor& Host, TSet<UClass*>& PreparedClasses) const
{
    for (const TSubclassOf<ATowerBase>& TowerClass : GetUsableClasses(LegendaryTowers))
    {
        if (!PreparedClasses.Contains(TowerClass.Get()))
        {
            PreparedClasses.Add(TowerClass.Get());
            TowerClass.GetDefaultObject()->PrecacheVisuals(Host);
        }
    }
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
    return !bSummoning && !IsActorBeingDestroyed() && GetPendingTower() == nullptr && HasUsableTowerPools();
}

bool ATowerSummoner::HasUsableTowerPools() const
{
    return NormalTowers.ContainsByPredicate(IsUsableTowerClass) &&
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
    ATowerBase* Tower = SpawnUnplacedTower(Star, SpawnTransform, ESpawnActorCollisionHandlingMethod::Undefined);
    if (Tower)
    {
        PendingTower = Tower;
        LastSummonedRarity = static_cast<ETowerSummonRarity>(Star - LowestTowerStar);
    }
    return Tower;
}

const TArray<TSubclassOf<ATowerBase>>& ATowerSummoner::GetTowerPool(int32 Star) const
{
    switch (Star)
    {
    case 1: return NormalTowers;
    case 2: return RareTowers;
    case 3: return EpicTowers;
    default: return LegendaryTowers;
    }
}

int32 ATowerSummoner::GetTowerStar(const ATowerBase& Tower) const
{
    const TSubclassOf<ATowerBase> TowerClass(Tower.GetClass());
    if (Tower.SummonStar >= LowestTowerStar && Tower.SummonStar <= HighestTowerStar)
    {
        return GetTowerPool(Tower.SummonStar).Contains(TowerClass) ? Tower.SummonStar : 0;
    }

    // A tower placed in the level can be identified when its class is in exactly one pool.
    int32 FoundStar = 0;
    for (int32 Star = LowestTowerStar; Star <= HighestTowerStar; ++Star)
    {
        if (GetTowerPool(Star).Contains(TowerClass))
        {
            if (FoundStar != 0)
            {
                return 0;
            }
            FoundStar = Star;
        }
    }
    return FoundStar;
}

ATowerBase* ATowerSummoner::SpawnUnplacedTower(int32 Star, const FTransform& SpawnTransform,
    ESpawnActorCollisionHandlingMethod CollisionHandling)
{
    const TArray<TSubclassOf<ATowerBase>> Classes = GetUsableClasses(GetTowerPool(Star));
    if (Classes.IsEmpty())
    {
        return nullptr;
    }
    const TSubclassOf<ATowerBase> TowerClass = Classes[FMath::RandRange(0, Classes.Num() - 1)];
    FActorSpawnParameters SpawnParameters;
    SpawnParameters.SpawnCollisionHandlingOverride = CollisionHandling;
    ATowerBase* Tower = GetWorld()->SpawnActor<ATowerBase>(TowerClass, SpawnTransform, SpawnParameters);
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

    Tower->SummonStar = Star;
    return Tower;
}

bool ATowerSummoner::CanResummonTower(const ATowerBase& Tower) const
{
    UWorld* World = GetWorld();
    const AT10GameStateBase* GameState = World ? World->GetGameState<AT10GameStateBase>() : nullptr;
    const int32 Star = GetTowerStar(Tower);
    return !bSummoning && !IsActorBeingDestroyed() && IsValid(&Tower) && !Tower.IsActorBeingDestroyed() &&
        Tower.GetWorld() == World && Tower.IsPlaced() && !Tower.IsTemporarySandCastle() && !Tower.IsHidden() && GameState &&
        GameState->CanSummon() && !World->IsPaused() && Star >= LowestTowerStar && Star < HighestTowerStar &&
        HasUsableTowerPools();
}

ATowerBase* ATowerSummoner::TryResummonTower(ATowerBase& Tower)
{
    if (!CanResummonTower(Tower))
    {
        return nullptr;
    }

    AT10GameStateBase* GameState = GetWorld()->GetGameState<AT10GameStateBase>();
    if (GameState->GetMana() < ResummonManaCost)
    {
        return nullptr;
    }

    TGuardValue<bool> SummoningGuard(bSummoning, true);
    const int32 Star = GetTowerStar(Tower);
    const int32 Roll = FMath::RandRange(1, 100);
    int32 NewStar = Star;
    if (Roll <= 15)
    {
        NewStar = FMath::Max(LowestTowerStar, Star - 1);
    }
    else if (Roll > 90)
    {
        NewStar = FMath::Min(HighestTowerStar, Star + 2);
    }
    else if (Roll > 40)
    {
        NewStar = Star + 1;
    }

    if (NewStar == Star)
    {
        if (!GameState->TrySpendMana(ResummonManaCost))
        {
            return nullptr;
        }

        // No replacement is spawned, so notify the feedback system directly.
        if (UT10TowerFeedbackSubsystem* Feedback = GetWorld()->GetSubsystem<UT10TowerFeedbackSubsystem>())
        {
            Feedback->NotifyResummonKept(&Tower);
        }
        return &Tower;
    }

    // Use the replacement's default scale and preserve the position of the tower's base.
    ATowerBase* Replacement = SpawnUnplacedTower(NewStar,
        FTransform(Tower.GetActorRotation(), Tower.GetActorLocation()), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Replacement)
    {
        return nullptr;
    }

    FVector Location = Tower.GetActorLocation();
    Location.Z += Replacement->GetPlacementHeightOffset() - Tower.GetPlacementHeightOffset();
    if ((!Replacement->GetActorLocation().Equals(Location) && !Replacement->SetActorLocation(Location)) ||
        !GameState->TrySpendMana(ResummonManaCost))
    {
        Replacement->Destroy();
        return nullptr;
    }

    Replacement->NextRelocationWave = Tower.NextRelocationWave;
    if (!Tower.Destroy())
    {
        Replacement->Destroy();
        GameState->AddMana(ResummonManaCost);
        return nullptr;
    }

    Replacement->ConfirmPlacement();
    return Replacement;
}
