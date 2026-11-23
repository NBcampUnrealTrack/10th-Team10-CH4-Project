#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TowerProjectile.generated.h"

class AEnemy;
class AController;
class USceneComponent;
class UPaperSprite;
class UPaperSpriteComponent;

enum class ETowerImpact : uint8 { SingleTarget, Area, LightningChain };

UCLASS()
class TEAM10_API ATowerProjectile : public AActor
{
    GENERATED_BODY()

public:
    ATowerProjectile();
    virtual void Tick(float DeltaTime) override;

    // Call before FinishSpawning so BeginPlay has a valid target.
    void InitializeProjectile(AEnemy* InTarget, float InDamage,
        AController* InDamageInstigator);

    void ConfigureAttackVisuals(float SpeedScale, int32 VisualTier, bool bSandArc, UPaperSprite* Variant);
    void ApplyAttackSprite(UPaperSpriteComponent& Destination, UPaperSprite* Variant, int32 VisualTier,
        bool bSandArc) const;
    UPaperSpriteComponent* GetVisualSprite() const { return Sprite.Get(); }

    void InitializeSlow(float InRatio, float InDuration, float InChance);
    void InitializeBurn(float InDamagePerSecond, float InDuration, float InChance);
    void SetImpact(ETowerImpact InImpact) { Impact = InImpact; }

protected:
    virtual void BeginPlay() override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
    TObjectPtr<UPaperSpriteComponent> Sprite;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile",
        meta = (ClampMin = "1.0"))
    float MoveSpeed = 1000.0f;

    // Additional local correction; the projectile's forward axis is +X.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile|Visual")
    FRotator SpriteRotationOffset = FRotator::ZeroRotator;

private:
    void FaceDirection(const FVector& Direction);
    void HitTarget();
    void ApplyImpact(AEnemy& Enemy);
    void ShowAreaImpact(const FVector& Center) const;
    void PrepareLightningChain(const AEnemy& PrimaryTarget);
    void TickLightningChain(float DeltaTime);

    TWeakObjectPtr<AEnemy> Target;
    TWeakObjectPtr<AController> DamageInstigator;
    float Damage = 0.0f;
    ETowerImpact Impact = ETowerImpact::SingleTarget;
    float SlowRatio = 0.0f;
    float SlowDuration = 0.0f;
    float SlowChance = 0.0f;
    float BurnDamagePerSecond = 0.0f;
    float BurnDuration = 0.0f;
    float BurnChance = 0.0f;
    UPROPERTY(Transient)
    TObjectPtr<UPaperSprite> AttackSpriteVariant;

    FVector OriginalSpritePosition = FVector::ZeroVector;
    float SpeedMultiplier = 1.0f;
    float InitialTargetDistance = 0.0f;
    int32 AttackVisualTier = 1;
    bool bUseSandArc = false;
    bool bHasHit = false;
    TArray<TWeakObjectPtr<AEnemy>, TInlineAllocator<4>> ChainTargets;
    FVector ChainHopStart = FVector::ZeroVector;
    float ChainHopElapsed = 0.0f;
    int32 ChainTargetIndex = 0;
};
