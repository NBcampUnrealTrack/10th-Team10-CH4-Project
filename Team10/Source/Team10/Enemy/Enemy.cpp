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
    Capsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Capsule->SetCollisionObjectType(ECC_Pawn);

    Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
    Capsule->SetCollisionResponseToChannel(
        ECC_WorldDynamic,
        ECR_Overlap
    );

    Capsule->SetGenerateOverlapEvents(true);
    Sprite = CreateDefaultSubobject<UPaperFlipbookComponent>(TEXT("Sprite"));
    Sprite->SetupAttachment(Capsule);
    Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

// Called when the game starts or when spawned
void AEnemy::BeginPlay()
{
    // BP에서 지정한 최대 체력을 기준으로 초기화
    MaxHp = FMath::Max(1.0f, MaxHp);
    CurrentHp = MaxHp;

    Super::BeginPlay();

    if (IsValid(Sprite.Get()))
    {
        Sprite->SetRelativeRotation(SpriteRotationOffset);
    }

    DistanceAlongPath = 0.0f;
    UpdatePathTransform();
}

float AEnemy::TakeDamage(
    float DamageAmount,
    const FDamageEvent& DamageEvent,
    AController* EventInstigator,
    AActor* DamageCauser
)
{
    if (CurrentHp <= 0.0f ||
        !FMath::IsFinite(DamageAmount) ||
        DamageAmount <= 0.0f)
    {
        return 0.0f;
    }

    const float AcceptedDamage = Super::TakeDamage(
        DamageAmount,
        DamageEvent,
        EventInstigator,
        DamageCauser
    );

    if (!FMath::IsFinite(AcceptedDamage) ||
        AcceptedDamage <= 0.0f)
    {
        return 0.0f;
    }

    const float AppliedDamage =
        FMath::Min(CurrentHp, AcceptedDamage);

    CurrentHp -= AppliedDamage;

    if (CurrentHp <= 0.0f)
    {
        SetActorTickEnabled(false);
        Destroy();
    }

    return AppliedDamage;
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

void AEnemy::SetPath(AEnemyPath* InPath)
{
    Path = InPath;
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
