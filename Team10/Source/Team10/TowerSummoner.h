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

    // Costs and placement validation belong to the caller.
    // Returns nullptr on failure; only charge the cost after a successful return.
    UFUNCTION(BlueprintCallable, Category = "Tower|Summon")
    ATowerBase* SummonTower(const FTransform& SpawnTransform);

    // All four pools must contain a usable class to preserve the fixed probabilities.
    UFUNCTION(BlueprintPure, Category = "Tower|Summon")
    bool CanSummon() const;

    UFUNCTION(BlueprintPure, Category = "Tower|Summon")
    ATowerBase* GetPendingTower() const;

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

    UPROPERTY(Transient)
    TWeakObjectPtr<ATowerBase> PendingTower;

    bool bSummoning = false;
};
