#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "Augment/T10AugmentTypes.h"
#include "TowerBase.generated.h"

class AEnemy;
class AEnemyPath;
class ATowerSandWall;
class ATowerProjectile;
class USceneComponent;
class UPaperSprite;
class UPaperSpriteComponent;
class USphereComponent;
class UPrimitiveComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UWidgetComponent;
class SProgressBar;
class UPointLightComponent;

UENUM(BlueprintType)
enum class ETowerAttackStyle : uint8
{
    Generic,
    Crossbow,
    Magic,
    Sand
};

UCLASS()
class TEAM10_API ATowerBase : public AActor
{
    GENERATED_BODY()

    friend class ATowerSandWall;

public:
    ATowerBase();
    virtual void Tick(float DeltaSeconds) override;

    // Face the target actor using yaw only. Function name retained for existing Blueprint calls.
    UFUNCTION(BlueprintCallable, CallInEditor, Category = "Tower|Camera")
    void FaceCamera();

    // The placement system calls this after validating and fixing the location.
    UFUNCTION(BlueprintCallable, Category = "Tower|Placement")
    void ConfirmPlacement();

    UFUNCTION(BlueprintPure, Category = "Tower|Placement")
    bool IsPlaced() const { return bIsPlaced; }
    bool IsTemporarySandCastle() const;

    FText GetTowerDisplayName() const;
    int32 GetTowerStar() const;
    FLinearColor GetTowerGradeColor() const;
    void PrecacheVisuals(AActor& Host) const;
    UPaperSpriteComponent* GetTowerSprite() const { return Sprite.Get(); }
    bool CanSell() const;
    bool TrySell();

    double GetPlacementHeightOffset() const;
    UPrimitiveComponent* GetTowerVisual() const;
    bool CanRelocate(int32 CurrentWave) const;
    bool TryRelocate(const FVector& Destination, int32 CurrentWave, ATowerBase* SwapTower = nullptr);

    UFUNCTION(BlueprintPure, Category = "Tower|Attack")
    float GetEffectiveAttackDamage() const;

    UFUNCTION(BlueprintPure, Category = "Tower|Attack")
    float GetEffectiveAttackInterval() const;

    UFUNCTION(BlueprintPure, Category = "Tower|Attack")
    float GetEffectiveAttackRadius() const;

    UFUNCTION(BlueprintCallable, Category = "Tower|Attack")
    void RefreshAttackRange();

    UFUNCTION(BlueprintPure, Category = "Tower|Attack")
    bool IsInAttackRange(const AActor* Target) const;

protected:
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;

    void UpdateTowerVisual();

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Tower|Camera")
    TObjectPtr<AActor> FacingTarget;

    // Automatically resolves the level actor for newly summoned towers.
    UPROPERTY(EditDefaultsOnly, Category = "Tower|Camera")
    TSoftClassPtr<AActor> FacingTargetClass;

    // Enable only for towers that should already be active when the level starts.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Placement", meta = (ExposeOnSpawn = "true"))
    bool bStartPlaced = false;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Tower|Placement")
    bool bIsPlaced = false;

    // A zero ratio or duration disables slow. Ratio 0.3 means 30% slower.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Debuff", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float SlowRatio = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Debuff", meta = (ClampMin = "0.0"))
    float SlowDuration = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Debuff", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float SlowChance = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Debuff|Burn", meta = (ClampMin = "0.0"))
    float BurnDamagePerSecond = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Debuff|Burn", meta = (ClampMin = "0.0"))
    float BurnDuration = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Debuff|Burn", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float BurnChance = 1.0f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tower")
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tower")
    TObjectPtr<UPaperSpriteComponent> Sprite;

    UPROPERTY(VisibleAnywhere, Category = "Tower|Visual")
    TObjectPtr<UStaticMeshComponent> TowerMeshComponent;

    UPROPERTY(EditDefaultsOnly, Category = "Tower|Visual")
    TObjectPtr<UStaticMesh> TowerMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tower")
    TObjectPtr<USphereComponent> AttackRange;


    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Attack",
        meta = (ClampMin = "1.0"))
    float AttackRadius = 450.0f;


    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Attack",
        meta = (ClampMin = "0.0"))
    float AttackDamage = 20.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Attack",
        meta = (ClampMin = "0.01"))
    float AttackInterval = 1.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tower|Attack")
    TSubclassOf<ATowerProjectile> ProjectileClass;

    virtual void EndPlay(
        const EEndPlayReason::Type EndPlayReason
    ) override;

    // 범위 안의 유효한 적 목록을 반환
    UFUNCTION(BlueprintPure, Category = "Tower|Attack")
    TArray<AEnemy*> GetEnemiesInRange() const;

private:
    friend class ATowerSummoner;

    UPROPERTY(VisibleAnywhere, Category = "Tower|Visual")
    TObjectPtr<UWidgetComponent> TowerNameplate;

    void ShowNameplate();

    int32 SummonStar = 0;
    int32 NextRelocationWave = 0;

    UPROPERTY(EditDefaultsOnly, Category = "Tower|Attack Visuals")
    ETowerAttackStyle AttackStyle = ETowerAttackStyle::Generic;

    UPROPERTY(EditDefaultsOnly, Category = "Tower|Attack Visuals", meta = (ClampMin = "1", ClampMax = "4"))
    int32 AttackVisualTier = 1;

    UPROPERTY(EditDefaultsOnly, Category = "Tower|Attack Visuals")
    TObjectPtr<UStaticMesh> AttackLauncherMesh;

    UPROPERTY(EditDefaultsOnly, Category = "Tower|Attack Visuals")
    TObjectPtr<UPaperSprite> AttackProjectileSprite;

    UPROPERTY(VisibleAnywhere, Category = "Tower|Attack Visuals")
    TObjectPtr<UStaticMeshComponent> AttackLauncher;

    UPROPERTY(VisibleAnywhere, Category = "Tower|Attack Visuals")
    TObjectPtr<UPaperSpriteComponent> AttackPreviewSprite;

    UPROPERTY(VisibleAnywhere, Category = "Tower|Attack Visuals")
    TObjectPtr<UPointLightComponent> AttackChargeLight;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UPaperSpriteComponent>> LoadedProjectiles;

    void InitializeAttackVisuals();
    void InitializeLoadedProjectiles();
    void UpdateLoadedProjectiles(double Now);
    void UpdateAttackVisuals(float DeltaSeconds);
    FVector GetLaunchLocation() const;
    void AimAttackLauncher(const AEnemy& Target, float DeltaSeconds);
    void PlayAttackVisuals();
    void UpdateSandDefense(float DeltaSeconds);
    AEnemyPath* FindSandWallSite(float& OutDistance) const;
    ATowerSandWall* SpawnSandWall(AEnemyPath& Path, float Distance, float BonusLifetime);
    TWeakObjectPtr<ATowerSandWall> ActiveSandWall;
    float SandWallCharge = 0.0f;
    UPROPERTY(Transient)
    float DisplayedSandCharge = 0.0f;
    void UpdateSandChargeGauge(float DeltaSeconds = 0.0f);
    UPROPERTY(VisibleAnywhere, Category = "Tower|Sand Defense")
    TObjectPtr<UWidgetComponent> SandChargeGauge;
    FVector SandChargeGaugeOffset = FVector::ZeroVector;
    TSharedPtr<SProgressBar> SandChargeProgress;

    TWeakObjectPtr<AEnemy> VisualAttackTarget;
    int32 NextLoadedProjectile = 0;
    float LoadedProjectileRadius = 0.0f;
    double LoadedProjectileHeightStep = 0.0;
    double LastAttackVisualTime = -1.0;
    bool StartMagicLaser(const AEnemy& Target);
    void UpdateMagicLaser(float DeltaSeconds);
    FVector GetMagicLaserOrigin() const;
    void SweepMagicLaser(const FVector& Start, const FVector& End);
    TArray<FVector> MagicLaserRoute;
    TSet<TWeakObjectPtr<AEnemy>> MagicLaserHits;
    int32 MagicLaserIndex = 0;
    FVector MagicLaserPosition = FVector::ZeroVector;
    double MagicLaserGroundOffset = 0.0;
    double NextAimUpdate = 0.0;

    void TryAttack();
    void StartAttackTimer();

    UFUNCTION()
    void HandleAugmentAcquired(const FT10AugmentData& Augment, int32 GroupCount);

    AEnemy* FindTarget() const;

    FTimerHandle AttackTimerHandle;
    UFUNCTION()
    void HandleRangeBeginOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComponent,
        int32 OtherBodyIndex,
        bool bFromSweep,
        const FHitResult& SweepResult
    );

    UFUNCTION()
    void HandleRangeEndOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor* OtherActor,
        UPrimitiveComponent* OtherComponent,
        int32 OtherBodyIndex
    );

    // 적을 소유하지 않고 참조만 유지
    TSet<TWeakObjectPtr<AEnemy>> EnemiesInRange;
};