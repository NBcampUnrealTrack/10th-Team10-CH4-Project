#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "TowerBase.generated.h"

class ACameraActor;
class AEnemy;
class ATowerProjectile;
class USceneComponent;
class UPaperSpriteComponent;
class USphereComponent;
class UPrimitiveComponent;

UCLASS()
class TEAM10_API ATowerBase : public AActor
{
    GENERATED_BODY()

public:
    ATowerBase();

    // Face the assigned camera using yaw only, preserving location, pitch and roll.
    UFUNCTION(BlueprintCallable, CallInEditor, Category = "Tower|Camera")
    void FaceCamera();

protected:
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;

    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Tower|Camera")
    TObjectPtr<ACameraActor> FacingCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tower")
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tower")
    TObjectPtr<UPaperSpriteComponent> Sprite;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tower")
    TObjectPtr<USphereComponent> AttackRange;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tower|Attack",
        meta = (ClampMin = "1.0"))
    float AttackRadius = 300.0f;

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
    void TryAttack();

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