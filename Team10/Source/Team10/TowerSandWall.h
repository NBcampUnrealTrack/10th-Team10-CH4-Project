#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TowerSandWall.generated.h"

class AEnemyPath;
class ATowerBase;
class UMaterialInterface;
class UStaticMesh;

UCLASS(NotBlueprintable)
class ATowerSandWall : public AActor
{
    GENERATED_BODY()

public:
    ATowerSandWall();
    static float GetTierLifetime(int32 Tier);
    void Build(AEnemyPath& Path, float Distance, int32 Tier, float BonusLifetime = 0.0f);
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void EndPlay(EEndPlayReason::Type Reason) override;

private:
    void AddShape(UStaticMesh* Mesh, UMaterialInterface* Material, const FVector& Size, const FVector& Bottom);

    UPROPERTY()
    TObjectPtr<USceneComponent> WallVisual;

    UPROPERTY()
    TObjectPtr<UStaticMesh> SphereMesh;

    UPROPERTY()
    TObjectPtr<UStaticMesh> CubeMesh;

    UPROPERTY()
    TSubclassOf<ATowerBase> CastleClass;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> Sand;

    UPROPERTY()
    TObjectPtr<UMaterialInterface> PackedSand;

    TWeakObjectPtr<AEnemyPath> BlockedPath;
    TWeakObjectPtr<ATowerBase> SummonedCastle;
    FVector WallSize = FVector(110.0, 300.0, 115.0);
    float VisualAge = 0.0f;
    float WallLifetime = 0.0f;
};
