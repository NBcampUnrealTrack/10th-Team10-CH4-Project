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

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Path")
    TObjectPtr<USplineComponent> Spline;
};