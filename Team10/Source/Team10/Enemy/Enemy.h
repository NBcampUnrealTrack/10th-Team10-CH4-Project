// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "Enemy.generated.h"


class AEnemyPath;
class AT10GameModeBase;
class AEnemySpawner;
class UCapsuleComponent;
class UPaperFlipbookComponent;

UCLASS()
class TEAM10_API AEnemy : public APawn
{
	GENERATED_BODY()

public:
    AEnemy();

    UFUNCTION(BlueprintPure, Category = "Enemy|Type")
    bool IsBoss() const { return bIsBoss; }

    void SetPath(AEnemyPath* InPath, float StartDistance = 0.0f);
    static int32 GetWaveEnemyCount(const UClass* EnemyClass);
    AEnemyPath* GetPath() const { return Path.Get(); }
    float GetPathDistance() const { return DistanceAlongPath; }
    FVector GetFootLocation() const
    {
        const double FootHeight = SpriteFootHeight.IsSet() ? SpriteFootHeight.GetValue() : 0.0;
        return GetActorLocation() + FVector(0.0, 0.0, FootHeight * GetActorScale3D().Z);
    }

    UFUNCTION(BlueprintCallable, Category = "Enemy|Debuff")
    void ApplySlow(float Ratio, float Duration);

    // Stronger burns replace weaker ones; equal strength refreshes duration.
    UFUNCTION(BlueprintCallable, Category = "Enemy|Debuff")
    void ApplyBurn(float DamagePerSecond, float Duration,
        AController* DamageInstigator = nullptr, AActor* DamageCauser = nullptr);

    UFUNCTION(BlueprintPure, Category = "Enemy|Debuff")
    bool IsBurning() const;

    UFUNCTION(BlueprintPure, Category = "Enemy|Debuff")
    float GetCurrentSlowRatio() const;

    UFUNCTION(BlueprintPure, Category = "Enemy|Movement")
    float GetEffectiveMoveSpeed() const;

    UFUNCTION(BlueprintPure, Category = "Enemy|Health")
    bool IsAlive() const { return CurrentHp > 0.0f && !IsActorBeingDestroyed(); }

    UFUNCTION(BlueprintPure, Category = "Enemy|Health")
    float GetCurrentHp() const { return CurrentHp; }

    UFUNCTION(BlueprintPure, Category = "Enemy|Health")
    float GetMaxHp() const { return MaxHp; }

protected:
    // Enable in boss Blueprint defaults. No spawner changes required.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Type")
    bool bIsBoss = false;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Health",
		meta = (ClampMin = "1.0"))
	float MaxHp = 100.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Enemy|Health")
	float CurrentHp = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UCapsuleComponent> Capsule;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UPaperFlipbookComponent> Sprite;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Movement")
	TObjectPtr<AEnemyPath> Path;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement", meta = (ClampMin = "0.0"))
	float MoveSpeed = 200.0f;

    // 추가
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Reward", meta = (ClampMin = "0"))
    int32 ManaReward = 0;

    // 추가
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Reward", meta = (ClampMin = "0"))
    int32 BaseDamage = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	FRotator SpriteRotationOffset = FRotator::ZeroRotator;

private:
    friend class AEnemySpawner;
    enum class ECombatTrait : uint8 { None, WolfKing, OrcKing, Dragon, Griffin };

    static ECombatTrait FindCombatTrait(const UClass* EnemyClass);
    static int32 GetBossSummonCount(const UClass* EnemyClass);
    static int32 GetSlimeTier(const UClass* EnemyClass);
    static int32 GetSlimeFamilySize(int32 Tier);
    int32 GetUnresolvedWaveCount() const;
    int32 GetTierBaseDamage() const;
    float GetMissingHealthRatio() const;
    float GetTraitSpeedMultiplier() const;
    void SummonDragonKings(AT10GameModeBase& GameMode);
    bool SpawnDescendant(UClass* ChildClass, float Distance, bool bSmall = false);
    int32 SpawnSlimeChildren();
    ECombatTrait CombatTrait = ECombatTrait::None;
    int32 DragonThresholdsProcessed = 0;
    bool bSmallSlime = false;
    bool bSplitOffspring = false;
    bool bWaveCountReserved = false;
    TWeakObjectPtr<AEnemySpawner> WaveSpawner;

    struct FActiveSlow
    {
        float Ratio = 0.0f;
        double ExpiresAt = 0.0;
    };

    float CalculateMoveSpeed(float SlowRatio) const;
    void TickBurn();
    void ScheduleBurnTick();
    FTimerHandle BurnTimerHandle;
    FTimerHandle HitFlashTimer;
    FLinearColor NormalSpriteColor = FLinearColor::White;
    void RestoreHitColor();
    float ActiveBurnDamagePerSecond = 0.0f;
    double BurnExpiresAt = 0.0;
    double LastBurnDamageTime = 0.0;
    TWeakObjectPtr<AController> BurnInstigator;
    TWeakObjectPtr<AActor> BurnCauser;

    TArray<FActiveSlow> ActiveSlows;
	float DistanceAlongPath = 0.0f;
	TOptional<double> SpriteFootHeight;
	double PathHeightCorrection = 0.0;

	void UpdatePathTransform();

    // 추가
    float MoveSpeedMultiplier = 1.0f; // 스폰 시 시간대 배율 저장
public:	

	virtual float TakeDamage(
		float DamageAmount,
		const FDamageEvent& DamageEvent,
		AController* EventInstigator,
		AActor* DamageCauser
	) override;
	// Called every frame
	virtual void Tick(float DeltaTime) override;


};
