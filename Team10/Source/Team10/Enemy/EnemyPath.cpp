// Fill out your copyright notice in the Description page of Project Settings.


#include "EnemyPath.h"
#include "Components/SplineComponent.h"

AEnemyPath::AEnemyPath()
{
	PrimaryActorTick.bCanEverTick = false;

	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Spline"));
	SetRootComponent(Spline);
}



