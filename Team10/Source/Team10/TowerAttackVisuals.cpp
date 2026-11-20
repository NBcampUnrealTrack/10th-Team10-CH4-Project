#include "TowerBase.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemy/Enemy.h"
#include "Engine/World.h"
#include "PaperSprite.h"
#include "PaperSpriteComponent.h"
#include "TowerProjectile.h"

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
    if (AttackStyle == ETowerAttackStyle::Generic || !ProjectileClass || IsHidden() ||
        GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    const double Now = GetWorld()->GetTimeSeconds();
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
