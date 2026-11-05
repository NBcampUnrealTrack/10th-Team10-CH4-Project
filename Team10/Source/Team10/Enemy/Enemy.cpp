// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemy.h"
#include "EnemyPath.h"

#include "Components/CapsuleComponent.h"
#include "PaperFlipbookComponent.h"
#include "Components/SplineComponent.h"

// Sets default values


AEnemy::AEnemy()
{
    PrimaryActorTick.bCanEverTick = true;

    Capsule = CreateDefaultSubobject<UCapsuleComponent>(
        TEXT("Capsule")
    );
    SetRootComponent(Capsule);

    Capsule->InitCapsuleSize(34.0f, 88.0f);
    Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    Sprite = CreateDefaultSubobject<UPaperFlipbookComponent>(
        TEXT("Sprite")
    );
    Sprite->SetupAttachment(Capsule);
    Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

// Called when the game starts or when spawned
void AEnemy::BeginPlay()
{
    Super::BeginPlay();

    if (IsValid(Sprite.Get()))
    {
        Sprite->SetRelativeRotation(SpriteRotationOffset);
    }

    DistanceAlongPath = 0.0f;
    UpdatePathTransform();
}
// Called every frame
void AEnemy::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (!IsValid(Path.Get()) || !IsValid(Path->Spline.Get()))
    {
        return;
    }

    const float PathLength = Path->Spline->GetSplineLength();

    if (PathLength <= KINDA_SMALL_NUMBER)
    {
        return;
    }

    const float SafeSpeed = FMath::Max(0.0f, MoveSpeed);

    DistanceAlongPath = FMath::Clamp(
        DistanceAlongPath + SafeSpeed * DeltaTime,
        0.0f,
        PathLength
    );

    UpdatePathTransform();

    if (DistanceAlongPath >= PathLength)
    {
        SetActorTickEnabled(false);

        // 기지 피해 처리는 나중에 이 위치에 추가합니다.
        Destroy();
    }
}

// Called to bind functionality to input
void AEnemy::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

}

void AEnemy::UpdatePathTransform()
{
    if (!IsValid(Path.Get()) || !IsValid(Path->Spline.Get()))
    {
        return;
    }

    const FVector NewLocation =
        Path->Spline->GetLocationAtDistanceAlongSpline(
            DistanceAlongPath,
            ESplineCoordinateSpace::World
        );

    FVector MoveDirection =
        Path->Spline->GetDirectionAtDistanceAlongSpline(
            DistanceAlongPath,
            ESplineCoordinateSpace::World
        );

    MoveDirection.Z = 0.0f;

    FRotator NewRotation = GetActorRotation();

    if (!MoveDirection.IsNearlyZero())
    {
        NewRotation = FRotator(
            0.0f,
            MoveDirection.Rotation().Yaw,
            0.0f
        );
    }

    SetActorLocationAndRotation(
        NewLocation,
        NewRotation,
        false
    );
}
