#include "TowerProjectile.h"

#include "Enemy/Enemy.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "PaperSpriteComponent.h"

ATowerProjectile::ATowerProjectile()
{
    PrimaryActorTick.bCanEverTick = true;
    InitialLifeSpan = 10.0f;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    SetRootComponent(SceneRoot);

    Sprite = CreateDefaultSubobject<UPaperSpriteComponent>(TEXT("Sprite"));
    Sprite->SetupAttachment(SceneRoot);
    Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ATowerProjectile::BeginPlay()
{
    // Preserve the sprite plane/orientation configured in the Blueprint.
    Sprite->SetRelativeRotation(
        Sprite->GetRelativeRotation().Quaternion() * SpriteRotationOffset.Quaternion());

    if (AEnemy* TargetEnemy = Target.Get())
    {
        FaceDirection(TargetEnemy->GetActorLocation() - GetActorLocation());
    }

    Super::BeginPlay();
}

void ATowerProjectile::FaceDirection(const FVector& Direction)
{
    if (!Direction.IsNearlyZero())
    {
        SetActorRotation(Direction.Rotation());
    }
}

void ATowerProjectile::InitializeProjectile(AEnemy* InTarget, float InDamage,
    AController* InDamageInstigator)
{
    Target = InTarget;
    Damage = FMath::IsFinite(InDamage) ? FMath::Max(0.0f, InDamage) : 0.0f;
    DamageInstigator = InDamageInstigator;
}

void ATowerProjectile::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (bHasHit || IsActorBeingDestroyed())
    {
        return;
    }

    AEnemy* TargetEnemy = Target.Get();
    if (!IsValid(TargetEnemy) || TargetEnemy->IsActorBeingDestroyed() ||
        !FMath::IsFinite(MoveSpeed) || MoveSpeed <= 0.0f)
    {
        Destroy();
        return;
    }

    const FVector CurrentLocation = GetActorLocation();
    const FVector TargetLocation = TargetEnemy->GetActorLocation();
    const FVector ToTarget = TargetLocation - CurrentLocation;
    const float DistanceToTarget = ToTarget.Size();
    const float StepDistance = MoveSpeed * FMath::Max(0.0f, DeltaTime);

    // Update even on the impact frame, before moving onto the target.
    FaceDirection(ToTarget);

    // No sweep: this projectile ignores obstacles and only hits its target.
    if (DistanceToTarget <= StepDistance || DistanceToTarget <= KINDA_SMALL_NUMBER)
    {
        SetActorLocation(TargetLocation);
        HitTarget();
        return;
    }

    SetActorLocation(CurrentLocation + ToTarget / DistanceToTarget * StepDistance);
}

void ATowerProjectile::HitTarget()
{
    if (bHasHit)
    {
        return;
    }

    bHasHit = true;
    SetActorTickEnabled(false);

    AEnemy* TargetEnemy = Target.Get();
    if (IsValid(TargetEnemy) && !TargetEnemy->IsActorBeingDestroyed())
    {
        UGameplayStatics::ApplyDamage(TargetEnemy, Damage,
            DamageInstigator.Get(), this, UDamageType::StaticClass());
    }

    Destroy();
}
