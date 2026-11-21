#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TowerSummoner.generated.h"

class ATowerBase;

UENUM(BlueprintType)
enum class ETowerSummonRarity : uint8
{
    Normal,
    Rare,
    Epic,
    Legendary
};

UCLASS()
class TEAM10_API ATowerSummoner : public AActor
{
    GENERATED_BODY()

public:
    ATowerSummoner();

    static constexpr int32 SummonManaCost = 100;
    static constexpr int32 ResummonManaCost = 150;
    static constexpr int32 SellManaRefund = SummonManaCost / 2;

    // Costs and placement validation belong to the caller.
    // Returns nullptr on failure; only charge the cost after a successful return.
    UFUNCTION(BlueprintCallable, Category = "Tower|Summon")
    ATowerBase* SummonTower(const FTransform& SpawnTransform);

    // All four pools must contain a usable class to support every rolled rarity.
    UFUNCTION(BlueprintPure, Category = "Tower|Summon")
    bool CanSummon() const;

    UFUNCTION(BlueprintPure, Category = "Tower|Summon")
    ATowerBase* GetPendingTower() const;

    bool CanResummonTower(const ATowerBase& Tower) const;
    void PrecacheLegendaryVisuals(AActor& Host, TSet<UClass*>& PreparedClasses) const;
    ATowerBase* TryResummonTower(ATowerBase& Tower);

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Tower|Summon")
    ETowerSummonRarity LastSummonedRarity = ETowerSummonRarity::Normal;

protected:
    // Register tower Blueprints with Start Placed disabled. Duplicate entries are ignored.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Summon", meta = (DisplayName = "Normal Towers (60%)"))
    TArray<TSubclassOf<ATowerBase>> NormalTowers;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Summon", meta = (DisplayName = "Rare Towers (28%)"))
    TArray<TSubclassOf<ATowerBase>> RareTowers;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Summon", meta = (DisplayName = "Epic Towers (10%)"))
    TArray<TSubclassOf<ATowerBase>> EpicTowers;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Summon", meta = (DisplayName = "Legendary Towers (2%)"))
    TArray<TSubclassOf<ATowerBase>> LegendaryTowers;

private:
    static TArray<TSubclassOf<ATowerBase>> GetUsableClasses(const TArray<TSubclassOf<ATowerBase>>& Pool);
    bool HasUsableTowerPools() const;
    const TArray<TSubclassOf<ATowerBase>>& GetTowerPool(int32 Star) const;
    int32 GetTowerStar(const ATowerBase& Tower) const;
    ATowerBase* SpawnUnplacedTower(int32 Star, const FTransform& SpawnTransform,
        ESpawnActorCollisionHandlingMethod CollisionHandling);

    UPROPERTY(Transient)
    TWeakObjectPtr<ATowerBase> PendingTower;

    bool bSummoning = false;
};
