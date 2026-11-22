#include "TowerSandWall.h"

#include "Components/StaticMeshComponent.h"
#include "Enemy/EnemyPath.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "TowerBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    constexpr float WallLifetimes[] = {3.0f, 6.0f, 10.0f};
    constexpr float RiseDuration = 0.35f;
    constexpr float SinkDuration = 0.40f;
    constexpr double GroundClearance = 5.0;
}

ATowerSandWall::ATowerSandWall()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    SetCanBeDamaged(false);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    WallVisual = CreateDefaultSubobject<USceneComponent>(TEXT("WallVisual"));
    WallVisual->SetupAttachment(GetRootComponent());

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FClassFinder<ATowerBase> Castle(TEXT("/Game/Tower/BP/Normal/NormalCastle"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> SandMaterial(
        TEXT("/Game/Tower/Meshes/LowPoly/Materials/M_Tower_sandLight.M_Tower_sandLight"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> PackedMaterial(
        TEXT("/Game/Tower/Meshes/LowPoly/Materials/M_Tower_sand.M_Tower_sand"));
    SphereMesh = Sphere.Object;
    CubeMesh = Cube.Object;
    CastleClass = Castle.Class;
    Sand = SandMaterial.Object;
    PackedSand = PackedMaterial.Object;
}

float ATowerSandWall::GetTierLifetime(int32 Tier)
{
    return WallLifetimes[FMath::Clamp(Tier, 1, 3) - 1];
}

void ATowerSandWall::Build(AEnemyPath& Path, float Distance, int32 Tier, float BonusLifetime)
{
    if (const ATowerBase* Defaults = CastleClass.GetDefaultObject(); Defaults && Defaults->TowerMesh)
    {
        WallSize = Defaults->TowerMesh->GetBoundingBox()
            .TransformBy(Defaults->TowerMeshComponent->GetRelativeTransform()).GetSize();
    }
    if (Tier == 1)
    {
        AddShape(SphereMesh, Sand, WallSize * FVector(1.0, 0.6, 0.61), FVector(0.0, -WallSize.Y * 0.2, 0.0));
        AddShape(SphereMesh, Sand, WallSize * FVector(1.0, 0.6, 0.74), FVector(0.0, WallSize.Y * 0.2, 0.0));
        AddShape(SphereMesh, Sand, WallSize * FVector(0.86, 0.55, 1.0), FVector::ZeroVector);
    }
    else if (Tier == 2)
    {
        AddShape(CubeMesh, PackedSand, WallSize * FVector(1.0, 1.0, 0.78), FVector::ZeroVector);
        AddShape(CubeMesh, Sand, WallSize * FVector(0.77, 0.95, 0.22), FVector(0.0, 0.0, WallSize.Z * 0.78));
    }
    else if (CastleClass)
    {
        const FTransform Transform = GetActorTransform();
        ATowerBase* Castle = GetWorld()->SpawnActorDeferred<ATowerBase>(
            CastleClass, Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (Castle)
        {
            Castle->bStartPlaced = false;
            Castle->FinishSpawning(Transform);
            if (const UPrimitiveComponent* Visual = Castle->GetTowerVisual())
            {
                const FBox Bounds = Visual->Bounds.GetBox();
                const FVector GroundCenter(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
                Castle->AddActorWorldOffset(GetActorLocation() - GroundCenter);
            }
            Castle->AttachToComponent(WallVisual, FAttachmentTransformRules::KeepWorldTransform);
            SummonedCastle = Castle;
        }
    }

    WallVisual->SetRelativeLocation(FVector(0.0, 0.0, -WallSize.Z - GroundClearance));
    BlockedPath = &Path;
    Path.AddSandBlocker(*this, FMath::Max(0.0f, Distance - static_cast<float>(WallSize.X * 0.5 + 28.0)));
    WallLifetime = GetTierLifetime(Tier) + BonusLifetime;
    VisualAge = 0.0f;
    SetLifeSpan(WallLifetime);
    SetActorTickEnabled(true);
}

void ATowerSandWall::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    VisualAge += DeltaSeconds;
    const float Rise = FMath::Clamp(VisualAge / RiseDuration, 0.0f, 1.0f);
    const float Sink = FMath::Clamp((WallLifetime - VisualAge) / SinkDuration, 0.0f, 1.0f);
    const double VisibleHeight = FMath::SmoothStep(0.0f, 1.0f, FMath::Min(Rise, Sink));
    WallVisual->SetRelativeLocation(FVector(0.0, 0.0, (VisibleHeight - 1.0) * (WallSize.Z + GroundClearance)));
    if (ATowerBase* Castle = SummonedCastle.Get())
    {
        if (!Castle->IsPlaced() && Rise >= 1.0f && Sink >= 1.0f)
        {
            Castle->ConfirmPlacement();
        }
        else if (Castle->IsPlaced() && Sink < 1.0f)
        {
            Castle->bIsPlaced = false;
            Castle->SetActorTickEnabled(false);
        }
    }
}

void ATowerSandWall::AddShape(UStaticMesh* Mesh, UMaterialInterface* Material, const FVector& Size, const FVector& Bottom)
{
    if (!Mesh)
    {
        return;
    }
    const FBox Bounds = Mesh->GetBoundingBox();
    const FVector Scale = Size / Bounds.GetSize();
    const FVector Pivot(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
    UStaticMeshComponent* Shape = NewObject<UStaticMeshComponent>(this);
    Shape->SetupAttachment(WallVisual);
    Shape->SetStaticMesh(Mesh);
    Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Shape->SetRelativeLocation(Bottom - Pivot * Scale);
    Shape->SetRelativeScale3D(Scale);
    if (Material)
    {
        Shape->SetMaterial(0, Material);
    }
    AddInstanceComponent(Shape);
    Shape->RegisterComponent();
}

void ATowerSandWall::EndPlay(EEndPlayReason::Type Reason)
{
    if (Reason == EEndPlayReason::Destroyed)
    {
        if (ATowerBase* Castle = SummonedCastle.Get())
        {
            Castle->Destroy();
        }
    }
    if (AEnemyPath* Path = BlockedPath.Get())
    {
        Path->RemoveSandBlocker(*this);
    }
    Super::EndPlay(Reason);
}
