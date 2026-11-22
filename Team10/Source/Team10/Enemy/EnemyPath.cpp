// Fill out your copyright notice in the Description page of Project Settings.


#include "EnemyPath.h"
#include "Components/SplineComponent.h"

AEnemyPath::AEnemyPath()
{
	PrimaryActorTick.bCanEverTick = false;

	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	SetRootComponent(Spline);
}

void AEnemyPath::AddSandBlocker(AActor& Wall, float Distance)
{
    SandBlockers.Add(&Wall, Distance);
}

void AEnemyPath::RemoveSandBlocker(AActor& Wall)
{
    SandBlockers.Remove(&Wall);
}

float AEnemyPath::LimitMovement(float CurrentDistance, float DesiredDistance) const
{
    for (const auto& Blocker : SandBlockers)
    {
        if (Blocker.Key.IsValid() && Blocker.Value >= CurrentDistance && Blocker.Value < DesiredDistance)
        {
            DesiredDistance = Blocker.Value;
        }
    }
    return DesiredDistance;
}
