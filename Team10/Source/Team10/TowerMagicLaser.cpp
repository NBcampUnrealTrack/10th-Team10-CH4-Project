#include "TowerBase.h"

#include "Components/LineBatchComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SplineComponent.h"
#include "Enemy/Enemy.h"
#include "Enemy/EnemyPath.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    constexpr float RouteSampleSpacing = 40.0f;
    constexpr float LaserSweepSpeed = 1200.0f;
}

FVector ATowerBase::GetMagicLaserOrigin() const
{
    FVector Home = AttackLauncher->GetComponentLocation();
    if (const UPrimitiveComponent* Visual = GetTowerVisual())
    {
        const FBox Bounds = Visual->Bounds.GetBox();
        Home = Bounds.GetCenter();
        Home.Z = Bounds.Max.Z;
    }
    Home.Z += 12.0;
    return Home;
}

bool ATowerBase::StartMagicLaser(const AEnemy& Target)
{
    const AEnemyPath* Path = Target.GetPath();
    if (!MagicLaserRoute.IsEmpty() || !IsValid(Path) || !IsValid(Path->Spline.Get()))
    {
        return false;
    }

    const USplineComponent& Spline = *Path->Spline;
    const float Length = Spline.GetSplineLength();
    if (Length <= UE_KINDA_SMALL_NUMBER)
    {
        return false;
    }
    const float Start = FMath::Clamp(Target.GetPathDistance(), 0.0f, Length);
    const auto PointAt = [&Spline](float Distance)
    {
        return Spline.GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
    };
    const FVector StartPoint = PointAt(Start);
    const double RadiusSquared = FMath::Square(static_cast<double>(GetEffectiveAttackRadius()));
    const FVector TowerLocation = GetActorLocation();
    if (FVector::DistSquaredXY(TowerLocation, StartPoint) > RadiusSquared)
    {
        return false;
    }

    const auto FindEdge = [&](float Direction)
    {
        float Current = Start;
        while (true)
        {
            const float Next = FMath::Clamp(Current + Direction * RouteSampleSpacing, 0.0f, Length);
            if (Next == Current || FVector::DistSquaredXY(TowerLocation, PointAt(Next)) > RadiusSquared)
            {
                return Current;
            }
            Current = Next;
        }
    };

    const float Low = FindEdge(-1.0f);
    const float High = FindEdge(1.0f);
    const double Height = Target.GetActorLocation().Z - StartPoint.Z;
    const bool bEnterAtLow = FVector::DistSquaredXY(TowerLocation, PointAt(Low)) <=
        FVector::DistSquaredXY(TowerLocation, PointAt(High));
    const float Entry = bEnterAtLow ? Low : High;
    const float Exit = bEnterAtLow ? High : Low;
    const int32 Segments = FMath::Max(1, FMath::CeilToInt(FMath::Abs(Exit - Entry) / RouteSampleSpacing));
    MagicLaserRoute.Reserve(Segments + 1);
    for (int32 Index = 0; Index <= Segments; ++Index)
    {
        MagicLaserRoute.Add(PointAt(FMath::Lerp(Entry, Exit, static_cast<float>(Index) / Segments)) +
            FVector(0.0, 0.0, Height));
    }
    MagicLaserIndex = 1;
    MagicLaserPosition = MagicLaserRoute[0];
    MagicLaserGroundOffset = Target.GetFootLocation().Z - Target.GetActorLocation().Z + 8.0;
    AttackChargeLight->SetLightColor(GetTowerGradeColor());
    AttackChargeLight->SetAttenuationRadius(150.0f);
    AttackChargeLight->SetIntensity(65.0f);
    return true;
}

void ATowerBase::UpdateMagicLaser(float DeltaSeconds)
{
    if (MagicLaserRoute.IsEmpty())
    {
        return;
    }

    ULineBatchComponent* Lines = GetWorld()->GetLineBatcher(UWorld::ELineBatcherType::WorldPersistent);
    const FLinearColor Color = GetTowerGradeColor();
    constexpr float ThicknessByTier[] = {1.25f, 1.5f, 2.0f};
    const float ThicknessScale = ThicknessByTier[FMath::Clamp(AttackVisualTier, 1, 3) - 1];
    const FVector GroundOffset(0.0, 0.0, MagicLaserGroundOffset);
    TArray<FBatchedLine, TInlineAllocator<24>> NeonStrokes;
    const auto AddNeonStroke = [&NeonStrokes, Color](const FVector& Start, const FVector& End,
        float Thickness, float Lifetime, float Brightness)
    {
        const FLinearColor Core = FMath::Lerp(Color, FLinearColor::White, 0.65f);
        NeonStrokes.Emplace(Start, End, Color.CopyWithNewOpacity(0.10f * Brightness),
            Lifetime, Thickness * 1.7f, SDPG_World);
        NeonStrokes.Emplace(Start, End, Color.CopyWithNewOpacity(0.30f * Brightness),
            Lifetime, Thickness, SDPG_World);
        NeonStrokes.Emplace(Start, End, Core.CopyWithNewOpacity(0.85f * Brightness),
            Lifetime, Thickness * 0.35f, SDPG_World);
    };
    double Remaining = LaserSweepSpeed * FMath::Max(0.0f, DeltaSeconds);
    while (Remaining > 0.0 && MagicLaserRoute.IsValidIndex(MagicLaserIndex))
    {
        const FVector Destination = MagicLaserRoute[MagicLaserIndex];
        if (FVector::DistSquaredXY(GetActorLocation(), Destination) > FMath::Square(GetEffectiveAttackRadius()))
        {
            MagicLaserIndex = MagicLaserRoute.Num();
            break;
        }
        const double Length = FVector::Dist(MagicLaserPosition, Destination);
        const double Step = FMath::Min(Remaining, Length);
        const FVector Next = Length > UE_SMALL_NUMBER
            ? FMath::Lerp(MagicLaserPosition, Destination, Step / Length) : Destination;
        if (HasAuthority())
        {
            SweepMagicLaser(MagicLaserPosition, Next);
        }
        if (Lines && !MagicLaserPosition.Equals(Next))
        {
            AddNeonStroke(MagicLaserPosition + GroundOffset, Next + GroundOffset,
                14.0f * ThicknessScale, 0.18f, 0.55f);
        }
        MagicLaserPosition = Next;
        if (Step < Length)
        {
            break;
        }
        ++MagicLaserIndex;
        Remaining -= Step;
    }

    if (Lines)
    {
        const FVector Contact = MagicLaserPosition + GroundOffset;
        AddNeonStroke(GetMagicLaserOrigin(), Contact, 10.0f * ThicknessScale, 0.04f, 1.0f);
        Lines->DrawLines(NeonStrokes);
        AttackChargeLight->SetWorldLocation(Contact + FVector(0.0, 0.0, 24.0));
        AttackChargeLight->SetVisibility(true);
    }
    if (!MagicLaserRoute.IsValidIndex(MagicLaserIndex))
    {
        MagicLaserRoute.Reset();
        MagicLaserHits.Reset();
        AttackChargeLight->SetVisibility(false);
    }
}

void ATowerBase::SweepMagicLaser(const FVector& Start, const FVector& End)
{
    TArray<FHitResult> Hits;
    constexpr float Radius = 18.0f;
    GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity,
        FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius),
        FCollisionQueryParams(SCENE_QUERY_STAT(MagicLaserSweep), false, this));
    for (const FHitResult& Hit : Hits)
    {
        AEnemy* Enemy = Cast<AEnemy>(Hit.GetActor());
        if (IsValid(Enemy) && Enemy->IsAlive() && IsInAttackRange(Enemy) && !MagicLaserHits.Contains(Enemy))
        {
            MagicLaserHits.Add(Enemy);
            UGameplayStatics::ApplyDamage(Enemy, GetEffectiveAttackDamage(), GetInstigatorController(),
                this, UDamageType::StaticClass());
        }
    }
}
