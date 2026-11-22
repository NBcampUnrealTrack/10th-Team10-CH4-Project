// Fill out your copyright notice in the Description page of Project Settings.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyPath.generated.h"

class USplineComponent;

UCLASS()
class TEAM10_API AEnemyPath : public AActor
{
    GENERATED_BODY()

public:
    AEnemyPath();
    void AddSandBlocker(AActor& Wall, float Distance);
    void RemoveSandBlocker(AActor& Wall);
    float LimitMovement(float CurrentDistance, float DesiredDistance) const;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Path")
    TObjectPtr<USplineComponent> Spline;

private:
    TMap<TWeakObjectPtr<AActor>, float> SandBlockers;
};
