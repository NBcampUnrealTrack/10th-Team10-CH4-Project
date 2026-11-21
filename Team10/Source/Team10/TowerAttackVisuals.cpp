#include "TowerBase.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemy/Enemy.h"
#include "Engine/World.h"
#include "LocalVertexFactory.h"
#include "Materials/MaterialInterface.h"
#include "PaperSprite.h"
#include "PaperSpriteComponent.h"
#include "PipelineStateCache.h"
#include "PSOPrecache.h"
#include "TowerProjectile.h"

namespace
{
    constexpr int32 LegendaryVisualTier = 4;
    constexpr int32 LegendaryProjectileCount = 4;
    constexpr double LegendaryOrbitPeriod = 12.0;
}

void ATowerBase::PrecacheVisuals(AActor& Host) const
{
    const auto PrecacheMesh = [&Host](UStaticMesh* Mesh, UStaticMeshComponent* Template)
    {
        if (Mesh && Template)
        {
            UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(
                &Host, NAME_None, RF_Transient, Template);
            Component->SetupAttachment(nullptr);
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Component->SetGenerateOverlapEvents(false);
            Component->SetStaticMesh(Mesh);
            Host.AddInstanceComponent(Component);
            Component->RegisterComponent();
            Component->PrecachePSOs();
        }
    };
    PrecacheMesh(TowerMesh, TowerMeshComponent);
    PrecacheMesh(AttackLauncherMesh, AttackLauncher);

    if (AttackProjectileSprite && PipelineStateCache::IsPSOPrecachingEnabled())
    {
        if (UMaterialInterface* Material = AttackProjectileSprite->GetDefaultMaterial())
        {
            FPSOPrecacheParams Params;
            Params.SetMobility(EComponentMobility::Movable);
            Material->PrecachePSOs(&FLocalVertexFactory::StaticType, Params);
        }
    }
}

void ATowerBase::InitializeAttackVisuals()
{
    AttackLauncher->SetStaticMesh(AttackLauncherMesh);
    AttackPreviewSprite->SetVisibility(false);
    AttackChargeLight->SetVisibility(false);

    const UPrimitiveComponent* Visual = GetTowerVisual();
    const ATowerProjectile* Projectile = ProjectileClass ? ProjectileClass->GetDefaultObject<ATowerProjectile>() : nullptr;
    const UPaperSpriteComponent* ProjectileSprite = Projectile ? Projectile->GetVisualSprite() : nullptr;
    if (!Visual || AttackStyle == ETowerAttackStyle::Generic || !ProjectileSprite)
    {
        return;
    }

    FVector Top = GetActorLocation();
    Top.Z = Visual->Bounds.GetBox().Max.Z;
    AttackLauncher->SetWorldLocation(Top);

    if (AttackStyle == ETowerAttackStyle::Crossbow || AttackStyle == ETowerAttackStyle::Magic)
    {
        Projectile->ApplyAttackSprite(*AttackPreviewSprite, AttackProjectileSprite, AttackVisualTier, false);
        AttackPreviewScale = AttackPreviewSprite->GetRelativeScale3D();
    }

    const FBox LauncherBounds = AttackLauncher->CalcBounds(FTransform::Identity).GetBox();
    if (AttackStyle == ETowerAttackStyle::Crossbow && AttackLauncherMesh)
    {
        AttackPreviewSprite->SetRelativeLocation(FVector(0, 0, LauncherBounds.Max.Z + 2));
    }
    else if (AttackStyle == ETowerAttackStyle::Sand && AttackLauncherMesh)
    {
        AttackPreviewSprite->SetRelativeLocation(FVector(LauncherBounds.Max.X * 0.8, 0, LauncherBounds.Max.Z));
    }
    else
    {
        AttackPreviewSprite->SetRelativeLocation(FVector(0, 0, 20));
        AttackChargeLight->SetRelativeLocation(AttackPreviewSprite->GetRelativeLocation());
        AttackChargeLight->SetAttenuationRadius(140.0f + 35.0f * AttackVisualTier);
        AttackChargeLight->SetLightColor(FLinearColor(0.55f, 0.2f, 1.0f));
    }
}

void ATowerBase::InitializeLoadedProjectiles()
{
    const UPrimitiveComponent* Visual = GetTowerVisual();
    if (AttackVisualTier != LegendaryVisualTier || AttackStyle != ETowerAttackStyle::Generic ||
        !Visual || !ProjectileClass || !AttackProjectileSprite)
    {
        return;
    }

    const FBox Bounds = Visual->Bounds.GetBox();
    const FVector Extent = Bounds.GetExtent();
    AttackLauncher->SetWorldLocation(Bounds.GetCenter());
    LoadedProjectileRadius = FMath::Max(44.0, Extent.Size2D() + 12.0);
    LoadedProjectileHeightStep = Extent.Z * 0.32;

    const ATowerProjectile* Projectile = ProjectileClass->GetDefaultObject<ATowerProjectile>();
    LoadedProjectiles.Reserve(LegendaryProjectileCount);
    for (int32 Index = 0; Index < LegendaryProjectileCount; ++Index)
    {
        UPaperSpriteComponent* Loaded = NewObject<UPaperSpriteComponent>(this);
        Loaded->SetupAttachment(AttackLauncher);
        Loaded->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Loaded->SetGenerateOverlapEvents(false);
        Loaded->SetCastShadow(false);
        Projectile->ApplyAttackSprite(*Loaded, AttackProjectileSprite, AttackVisualTier, false);
        Loaded->SetRelativeRotation(FRotator(90.0, 0.0, 0.0));
        Loaded->SetRelativeScale3D(Loaded->GetRelativeScale3D() * 0.65f);
        Loaded->RegisterComponent();
        LoadedProjectiles.Add(Loaded);
    }
    UpdateLoadedProjectiles(GetWorld()->GetTimeSeconds());
}

void ATowerBase::UpdateLoadedProjectiles(double Now)
{
    const double OrbitAngle = FMath::Fmod(Now, LegendaryOrbitPeriod) * (2.0 * PI / LegendaryOrbitPeriod);
    const double BobAmplitude = FMath::Min(5.0, LoadedProjectileHeightStep * 0.25);
    for (int32 Index = NextLoadedProjectile; Index < LoadedProjectiles.Num(); ++Index)
    {
        const double Phase = (Index + 0.5) * (2.0 * PI / LegendaryProjectileCount);
        const double Angle = OrbitAngle + Phase;
        const double HeightOffset = (Index - (LegendaryProjectileCount - 1) * 0.5) * LoadedProjectileHeightStep;
        const double Hover = HeightOffset + BobAmplitude * FMath::Sin(Now * 3.5 + Phase);
        LoadedProjectiles[Index]->SetRelativeLocation(FVector(
            FMath::Cos(Angle) * LoadedProjectileRadius, FMath::Sin(Angle) * LoadedProjectileRadius, Hover));
    }
}

FVector ATowerBase::GetLaunchLocation() const
{
    if (AttackStyle != ETowerAttackStyle::Generic && GetTowerVisual())
    {
        return AttackPreviewSprite->GetComponentLocation();
    }

    FVector Location = GetActorLocation();
    if (const UPrimitiveComponent* Visual = GetTowerVisual())
    {
        Location.Z = Visual->Bounds.GetBox().Max.Z;
    }
    return Location;
}

void ATowerBase::AimAttackLauncher(const AEnemy& Target, float DeltaSeconds)
{
    if (!AttackLauncherMesh)
    {
        return;
    }

    const FVector Direction = Target.GetActorLocation() - AttackLauncher->GetComponentLocation();
    if (Direction.IsNearlyZero())
    {
        return;
    }

    FRotator Rotation = AttackLauncher->GetComponentRotation();
    const float TargetYaw = Direction.Rotation().Yaw;
    Rotation.Yaw = DeltaSeconds > 0.0f
        ? FMath::FixedTurn(Rotation.Yaw, TargetYaw, 540.0f * DeltaSeconds) : TargetYaw;
    AttackLauncher->SetWorldRotation(Rotation);
}

void ATowerBase::PlayAttackVisuals()
{
    LastAttackVisualTime = GetWorld()->GetTimeSeconds();
    ChargeStartTime = LastAttackVisualTime;
    if (LoadedProjectiles.IsValidIndex(NextLoadedProjectile))
    {
        LoadedProjectiles[NextLoadedProjectile++]->SetVisibility(false);
        if (NextLoadedProjectile == LoadedProjectiles.Num())
        {
            NextLoadedProjectile = 0;
            UpdateLoadedProjectiles(LastAttackVisualTime);
            for (UPaperSpriteComponent* Loaded : LoadedProjectiles)
            {
                Loaded->SetVisibility(true);
            }
        }
    }
    if (AttackStyle == ETowerAttackStyle::Crossbow || AttackStyle == ETowerAttackStyle::Magic)
    {
        AttackPreviewSprite->SetVisibility(false);
    }
    if (AttackStyle == ETowerAttackStyle::Magic)
    {
        AttackChargeLight->SetVisibility(false);
    }
}

void ATowerBase::UpdateAttackVisuals(float DeltaSeconds)
{
    if (!ProjectileClass || IsHidden() ||
        GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    const double Now = GetWorld()->GetTimeSeconds();
    if (AttackStyle == ETowerAttackStyle::Generic)
    {
        if (!LoadedProjectiles.IsEmpty())
        {
            UpdateLoadedProjectiles(Now);
        }
        return;
    }
    const float Interval = GetEffectiveAttackInterval();
    const double SinceShot = LastAttackVisualTime < 0.0 ? Interval : Now - LastAttackVisualTime;
    if (AttackStyle == ETowerAttackStyle::Magic)
    {
        if (ChargeStartTime < 0.0)
        {
            ChargeStartTime = Now;
        }

        const float Charge = FMath::Clamp(static_cast<float>((Now - ChargeStartTime) / Interval), 0.0f, 1.0f);
        const float Pulse = 0.92f + 0.08f * FMath::Sin(Now * 12.0);
        const bool bShowCharge = Charge > 0.06f;
        AttackPreviewSprite->SetRelativeScale3D(AttackPreviewScale * (0.15f + 0.70f * Charge) * Pulse);
        AttackPreviewSprite->SetVisibility(bShowCharge);
        AttackChargeLight->SetIntensity((120.0f + 110.0f * AttackVisualTier) * FMath::Square(Charge) * Pulse);
        AttackChargeLight->SetVisibility(bShowCharge);
        return;
    }

    if (!AttackLauncherMesh)
    {
        return;
    }
    if (Now >= NextAimUpdate)
    {
        VisualAttackTarget = FindTarget();
        NextAimUpdate = Now + 0.10;
    }
    if (const AEnemy* Target = VisualAttackTarget.Get(); Target && Target->IsAlive())
    {
        AimAttackLauncher(*Target, DeltaSeconds);
    }

    if (AttackStyle == ETowerAttackStyle::Crossbow)
    {
        AttackPreviewSprite->SetVisibility(SinceShot >= FMath::Min(0.14f, Interval * 0.32f));
        return;
    }

    const float TossLength = FMath::Min(0.24f, Interval * 0.64f);
    const float TossProgress = FMath::Clamp(static_cast<float>(SinceShot) / TossLength, 0.0f, 1.0f);
    const float Windup = VisualAttackTarget.IsValid()
        ? FMath::GetMappedRangeValueClamped(FVector2D(0.70, 1.0), FVector2D(0.0, 1.0),
            GetWorldTimerManager().GetTimerElapsed(AttackTimerHandle) / Interval)
        : 0.0f;
    FRotator Rotation = AttackLauncher->GetComponentRotation();
    Rotation.Pitch = TossProgress < 1.0f ? FMath::Lerp(38.0f, 0.0f, TossProgress) : -27.0f * Windup;
    AttackLauncher->SetWorldRotation(Rotation);
}
