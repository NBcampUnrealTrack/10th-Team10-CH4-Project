#include "TowerBase.h"

#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Components/SplineComponent.h"
#include "Components/WidgetComponent.h"
#include "Enemy/Enemy.h"
#include "Enemy/EnemyPath.h"
#include "EngineUtils.h"
#include "GameMode/T10GamePhase.h"
#include "GameState/T10GameStateBase.h"
#include "Application/SlateApplicationBase.h"
#include "Brushes/SlateColorBrush.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "TowerSandWall.h"

namespace
{
    constexpr float WallChargeTime = 15.0f;
}

void ATowerBase::UpdateSandDefense(float DeltaSeconds)
{
    if (AttackStyle != ETowerAttackStyle::Sand || !HasAuthority() || IsTemporarySandCastle())
    {
        return;
    }
    UWorld* World = GetWorld();
    const AT10GameStateBase* State = World->GetGameState<AT10GameStateBase>();
    if (!State)
    {
        return;
    }
    const ET10GamePhase Phase = State->GetPhase();
    if (Phase == ET10GamePhase::Preparing || Phase == ET10GamePhase::InWave)
    {
        SandWallCharge = FMath::Min(WallChargeTime, SandWallCharge + DeltaSeconds);
    }
    UpdateSandChargeGauge(DeltaSeconds);
    if (Phase != ET10GamePhase::InWave || SandWallCharge < WallChargeTime || ActiveSandWall.IsValid())
    {
        return;
    }
    constexpr float FacingDistance = 200.0f;
    float Distance = 0.0f;
    AEnemyPath* Path = FindSandWallSite(Distance);
    if (!Path)
    {
        return;
    }

    const FVector Center = Path->Spline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
    const FVector Direction = Path->Spline->GetDirectionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
    const FVector Across = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal();
    const double Side = FVector::DotProduct(GetActorLocation() - Center, Across);
    ATowerBase* Partner = nullptr;
    float PartnerDistance = 0.0f;
    float BestPairGap = FacingDistance;
    for (TActorIterator<ATowerBase> It(World); It; ++It)
    {
        if (*It == this || !It->IsPlaced() || It->IsHidden() || It->IsTemporarySandCastle() ||
            It->AttackStyle != ETowerAttackStyle::Sand ||
            Side * FVector::DotProduct(It->GetActorLocation() - Center, Across) >= 0.0)
        {
            continue;
        }
        float OtherDistance = 0.0f;
        if (It->FindSandWallSite(OtherDistance) == Path && FMath::Abs(OtherDistance - Distance) < BestPairGap)
        {
            Partner = *It;
            PartnerDistance = OtherDistance;
            BestPairGap = FMath::Abs(OtherDistance - Distance);
        }
    }
    if (Partner && (Partner->ActiveSandWall.IsValid() || Partner->SandWallCharge < WallChargeTime))
    {
        return;
    }

    const bool bPartnerBuilds = Partner && Partner->AttackVisualTier > AttackVisualTier;
    ATowerBase* Builder = bPartnerBuilds ? Partner : this;
    const float BonusLifetime = Partner
        ? ATowerSandWall::GetTierLifetime(bPartnerBuilds ? AttackVisualTier : Partner->AttackVisualTier) : 0.0f;
    ATowerSandWall* Wall = Builder->SpawnSandWall(*Path, bPartnerBuilds ? PartnerDistance : Distance, BonusLifetime);
    if (!Wall)
    {
        return;
    }
    ActiveSandWall = Wall;
    SandWallCharge = 0.0f;
    UpdateSandChargeGauge();
    if (Partner)
    {
        Partner->ActiveSandWall = Wall;
        Partner->SandWallCharge = 0.0f;
        Partner->UpdateSandChargeGauge();
    }
}

void ATowerBase::UpdateSandChargeGauge(float DeltaSeconds)
{
    const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
    if (!SandChargeProgress.IsValid() && GetNetMode() != NM_DedicatedServer && FSlateApplicationBase::IsInitialized())
    {
        const UPrimitiveComponent* Visual = GetTowerVisual();
        if (Visual)
        {
            const FBox Bounds = Visual->Bounds.GetBox();
            constexpr float GaugeWidth = 14.0f;
            constexpr float GaugeHeight = 140.0f;
            constexpr float SideClearance = 12.0f;
            // Keep the right-hand offset from the initial camera view.
            const FRotator ViewYaw(0.0, Camera ? Camera->GetCameraRotation().Yaw : 0.0, 0.0);
            const FVector Right = ViewYaw.RotateVector(FVector::RightVector);
            const double SideExtent = FVector::DotProduct(Bounds.GetExtent(), Right.GetAbs());
            SandChargeGaugeOffset = Bounds.GetCenter() - GetActorLocation() +
                Right * (SideExtent + SideClearance + GaugeWidth * 0.5);

            static const FProgressBarStyle Style = FProgressBarStyle()
                .SetBackgroundImage(FSlateColorBrush(FLinearColor(0.07f, 0.06f, 0.05f, 0.85f)))
                .SetFillImage(FSlateColorBrush(FLinearColor::White));
            SandChargeGauge->SetDrawAtDesiredSize(false);
            SandChargeGauge->SetDrawSize(FVector2D(GaugeWidth, GaugeHeight));
            SandChargeGauge->SetSlateWidget(
                SAssignNew(SandChargeProgress, SProgressBar)
                    .Visibility(EVisibility::HitTestInvisible)
                    .Style(&Style)
                    .BarFillType(EProgressBarFillType::BottomToTop)
                    .BarFillStyle(EProgressBarFillStyle::Scale)
                    .BorderPadding(FVector2D(0.5, 2.0)));
            SandChargeGauge->SetVisibility(true);
        }
    }

    // A stalled frame can advance gameplay time without drawing the intervening fill.
    constexpr float MaxVisualStep = 1.0f / 15.0f;
    constexpr float VisualCatchUpRate = 1.5f;
    const float VisualStep = FMath::Clamp(DeltaSeconds, 0.0f, MaxVisualStep) * VisualCatchUpRate;
    DisplayedSandCharge = FMath::Min(SandWallCharge, DisplayedSandCharge + VisualStep);
    if (SandChargeProgress.IsValid())
    {
        const FVector Anchor = GetActorLocation() + SandChargeGaugeOffset;
        SandChargeGauge->SetWorldLocation(Anchor);
        if (Camera)
        {
            FVector ToCamera = Camera->GetCameraLocation() - Anchor;
            ToCamera.Z = 0.0;
            if (!ToCamera.IsNearlyZero())
            {
                SandChargeGauge->SetWorldRotation(FRotator(0.0, ToCamera.Rotation().Yaw, 0.0));
            }
        }
        SandChargeProgress->SetPercent(TOptional<float>(DisplayedSandCharge / WallChargeTime));
    }
}

AEnemyPath* ATowerBase::FindSandWallSite(float& OutDistance) const
{
    constexpr float PreferredLead = 125.0f;
    constexpr float MinimumLead = 75.0f;
    constexpr float LeadStep = 10.0f;
    const FVector TowerLocation = GetActorLocation();
    const double RangeSquared = FMath::Square(GetEffectiveAttackRadius());
    double BestEnemyDistance = -1.0;
    AEnemyPath* BestPath = nullptr;

    for (const AEnemy* Enemy : GetEnemiesInRange())
    {
        AEnemyPath* Path = Enemy->GetPath();
        const USplineComponent* Spline = Path ? Path->Spline.Get() : nullptr;
        const double EnemyDistance = FVector::DistSquaredXY(TowerLocation, Enemy->GetActorLocation());
        if (!Spline || EnemyDistance <= BestEnemyDistance)
        {
            continue;
        }

        const float EnemyAlong = Enemy->GetPathDistance();
        const float MaxLead = FMath::Min(PreferredLead, Spline->GetSplineLength() - EnemyAlong - 1.0f);
        for (float Lead = MaxLead; Lead >= MinimumLead; Lead -= LeadStep)
        {
            const float Along = EnemyAlong + Lead;
            const FVector Candidate = Spline->GetLocationAtDistanceAlongSpline(Along, ESplineCoordinateSpace::World);
            if (FVector::DistSquaredXY(TowerLocation, Candidate) <= RangeSquared)
            {
                BestPath = Path;
                BestEnemyDistance = EnemyDistance;
                OutDistance = Along;
                break;
            }
        }
    }
    return BestPath;
}

ATowerSandWall* ATowerBase::SpawnSandWall(AEnemyPath& Path, float Distance, float BonusLifetime)
{
    UWorld* World = GetWorld();
    const USplineComponent* Spline = Path.Spline;
    FVector Location = Spline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
    FHitResult Ground;
    if (World->LineTraceSingleByObjectType(Ground, Location + FVector(0, 0, 90), Location - FVector(0, 0, 400),
        FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(TowerSandWall), true, this)))
    {
        Location.Z = Ground.ImpactPoint.Z;
    }
    const float Yaw = Spline->GetDirectionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World).Rotation().Yaw;
    FActorSpawnParameters Params;
    Params.Owner = this;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ATowerSandWall* Wall = World->SpawnActor<ATowerSandWall>(Location, FRotator(0.0, Yaw, 0.0), Params);
    if (Wall)
    {
        Wall->Build(Path, Distance, AttackVisualTier, BonusLifetime);
    }
    return Wall;
}
