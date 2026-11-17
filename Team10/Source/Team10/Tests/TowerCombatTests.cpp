#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "../Enemy/Enemy.h"
#include "../TowerBase.h"
#include "../TowerProjectile.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Components/SphereComponent.h"
#include "UObject/UnrealType.h"
#include "Camera/CameraActor.h"
#include "PaperSpriteComponent.h"
#include "Paper2DModule.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTowerCombatTest, "Team10.Combat.PlacementAndSlow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTowerCombatTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->SetGameInstance(NewObject<UGameInstance>(GEngine));
    FURL TestURL;
    TestURL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
    World->SetGameMode(TestURL);
    World->InitializeActorsForPlay(TestURL);
    World->BeginPlay();
    TestNotNull(TEXT("Authority game mode for pawn damage"), World->GetAuthGameMode());

    AEnemy* Enemy = World->SpawnActor<AEnemy>();
    ATowerBase* Tower = World->SpawnActor<ATowerBase>();
    if (!TestNotNull(TEXT("Enemy"), Enemy) || !TestNotNull(TEXT("Tower"), Tower))
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
        return false;
    }
    TestFalse(TEXT("Spawned tower waits for placement"), Tower->IsPlaced());
    const FVector Location = Tower->GetActorLocation();
    Tower->ConfirmPlacement();
    Tower->ConfirmPlacement();
    TestTrue(TEXT("Placement confirmation is repeatable"), Tower->IsPlaced());
    TestTrue(TEXT("Confirmation preserves location"), Tower->GetActorLocation().Equals(Location));

    ACameraActor* FacingCamera = World->SpawnActor<ACameraActor>();
    const FRotator OriginalRotation = Tower->GetActorRotation();
    FindFProperty<FObjectPropertyBase>(ATowerBase::StaticClass(), TEXT("FacingTarget"))
        ->SetObjectPropertyValue_InContainer(Tower, FacingCamera);
    FacingCamera->SetActorLocation(Location + FVector(500.0f, 300.0f, 700.0f));
    Tower->SetActorRotation(FRotator(10.0f, 0.0f, 15.0f));
    Tower->FaceCamera();
    TestTrue(TEXT("Facing camera preserves pitch"), FMath::IsNearlyEqual(Tower->GetActorRotation().Pitch, 10.0f));
    TestTrue(TEXT("Facing camera preserves roll"), FMath::IsNearlyEqual(Tower->GetActorRotation().Roll, 15.0f));
    FacingCamera->SetActorLocation(Location + FVector(-500.0f, 300.0f, 900.0f));
    Tower->Tick(0.016f);
    FVector SpriteNormal = Tower->FindComponentByClass<UPaperSpriteComponent>()
        ->GetComponentTransform().TransformVectorNoScale(PaperAxisZ);
    SpriteNormal.Z = 0.0f;
    FVector ToCamera = FacingCamera->GetActorLocation() - Location;
    ToCamera.Z = 0.0f;
    TestTrue(TEXT("Placed tower follows camera yaw"),
        FVector::DotProduct(SpriteNormal.GetSafeNormal(), ToCamera.GetSafeNormal()) > 0.999f);
    TestTrue(TEXT("Facing camera preserves position"), Tower->GetActorLocation().Equals(Location));
    FindFProperty<FObjectPropertyBase>(ATowerBase::StaticClass(), TEXT("FacingTarget"))
        ->SetObjectPropertyValue_InContainer(Tower, nullptr);
    Tower->SetActorRotation(OriginalRotation);
    FacingCamera->Destroy();

    // Horizontal range ignores height above and below the tower.
    const FVector OriginalEnemyLocation = Enemy->GetActorLocation();
    Enemy->SetActorLocation(Location + FVector(Tower->GetEffectiveAttackRadius() - 1.0f, 0.0f, 10000.0f));
    TestTrue(TEXT("Horizontal range includes a high target"), Tower->IsInAttackRange(Enemy));
    Enemy->SetActorLocation(Location + FVector(Tower->GetEffectiveAttackRadius() + 1.0f, 0.0f, 0.0f));
    TestFalse(TEXT("Horizontal range rejects targets beyond radius"), Tower->IsInAttackRange(Enemy));
    Enemy->SetActorLocation(Location + FVector(0.0f, 0.0f, -10000.0f));
    TestTrue(TEXT("Horizontal range ignores vertical distance"), Tower->IsInAttackRange(Enemy));
    Enemy->SetActorLocation(OriginalEnemyLocation);

    // A tower confirmed before BeginPlay must retain that state.
    ATowerBase* DeferredTower = World->SpawnActorDeferred<ATowerBase>(
        ATowerBase::StaticClass(), FTransform::Identity);
    DeferredTower->ConfirmPlacement();
    DeferredTower->FinishSpawning(FTransform::Identity);
    TestTrue(TEXT("Early confirmation survives BeginPlay"), DeferredTower->IsPlaced());

    const float BaseSpeed = Enemy->GetEffectiveMoveSpeed();
    Enemy->ApplySlow(0.3f, 10.0f);
    Enemy->ApplySlow(0.6f, 1.0f);
    TestTrue(TEXT("Strongest slow wins"),
        FMath::IsNearlyEqual(Enemy->GetEffectiveMoveSpeed(), BaseSpeed * 0.4f, 0.001f));
    auto AdvanceTime = [World](float Seconds)
    {
        const int32 Steps = FMath::CeilToInt(Seconds / 0.05f);
        for (int32 Step = 0; Step < Steps; ++Step)
        {
            // TimerManager ticks once per engine frame, including in a synthetic world.
            ++GFrameCounter;
            World->Tick(LEVELTICK_All, 0.05f);
        }
    };
    AdvanceTime(1.1f);
    TestTrue(TEXT("Weaker slow remains after stronger expires"),
        FMath::IsNearlyEqual(Enemy->GetEffectiveMoveSpeed(), BaseSpeed * 0.7f, 0.001f));
    Enemy->ApplySlow(0.3f, 20.0f);
    Enemy->ApplySlow(0.3f, 0.1f);
    AdvanceTime(10.0f);
    TestTrue(TEXT("Refresh extends duration without shortening it"),
        FMath::IsNearlyEqual(Enemy->GetCurrentSlowRatio(), 0.3f));
    AdvanceTime(11.0f);
    TestEqual(TEXT("Expiry restores base speed"), Enemy->GetEffectiveMoveSpeed(), BaseSpeed);
    Enemy->ApplySlow(-1.0f, 10.0f);
    Enemy->ApplySlow(0.5f, 0.0f);
    TestEqual(TEXT("Invalid effects do not change speed"), Enemy->GetEffectiveMoveSpeed(), BaseSpeed);

    auto FireAtEnemy = [World, Enemy](float Damage, float Chance, float BurnChance = 0.0f)
    {
        ATowerProjectile* Projectile = World->SpawnActorDeferred<ATowerProjectile>(
            ATowerProjectile::StaticClass(), FTransform(Enemy->GetActorLocation()));
        Projectile->InitializeProjectile(Enemy, Damage, nullptr);
        Projectile->InitializeSlow(0.5f, 3.0f, Chance);
        Projectile->InitializeBurn(2.0f, 0.5f, BurnChance);
        Projectile->FinishSpawning(FTransform(Enemy->GetActorLocation()));
        Projectile->Tick(0.01f);
        return Projectile;
    };

    FireAtEnemy(10.0f, 0.0f);
    TestEqual(TEXT("Impact applies damage"), Enemy->GetCurrentHp(), Enemy->GetMaxHp() - 10.0f);
    TestEqual(TEXT("Zero probability never slows"), Enemy->GetCurrentSlowRatio(), 0.0f);
    ATowerProjectile* Projectile = FireAtEnemy(10.0f, 1.0f);
    TestEqual(TEXT("Guaranteed impact slow"), Enemy->GetCurrentSlowRatio(), 0.5f);
    const float HpAfterHit = Enemy->GetCurrentHp();
    Projectile->Tick(0.01f);
    TestEqual(TEXT("Projectile cannot damage twice"), Enemy->GetCurrentHp(), HpAfterHit);
    TestFalse(TEXT("Zero burn chance does not ignite"), Enemy->IsBurning());
    FireAtEnemy(0.0f, 0.0f, 1.0f);
    TestTrue(TEXT("Burn activates"), Enemy->IsBurning());
    Enemy->ApplyBurn(1.0f, 10.0f);
    AdvanceTime(0.6f);
    TestTrue(TEXT("Short burn deals proportional damage and ignores weaker burns"),
        FMath::IsNearlyEqual(Enemy->GetCurrentHp(), HpAfterHit - 1.0f, 0.001f));
    TestFalse(TEXT("Burn expires"), Enemy->IsBurning());
    const float HpAfterBurn = Enemy->GetCurrentHp();
    AdvanceTime(1.0f);
    TestEqual(TEXT("Expired burn stops damage"), Enemy->GetCurrentHp(), HpAfterBurn);

    // Exercise the actual tower attack path so missing effect forwarding is caught.
    FindFProperty<FClassProperty>(ATowerBase::StaticClass(), TEXT("ProjectileClass"))
        ->SetObjectPropertyValue_InContainer(Tower, ATowerProjectile::StaticClass());
    FindFProperty<FFloatProperty>(ATowerBase::StaticClass(), TEXT("AttackDamage"))
        ->SetPropertyValue_InContainer(Tower, 0.0f);
    FindFProperty<FFloatProperty>(ATowerBase::StaticClass(), TEXT("BurnDamagePerSecond"))
        ->SetPropertyValue_InContainer(Tower, 2.0f);
    FindFProperty<FFloatProperty>(ATowerBase::StaticClass(), TEXT("BurnDuration"))
        ->SetPropertyValue_InContainer(Tower, 3.0f);
    Tower->FindComponentByClass<USphereComponent>()->UpdateOverlaps();
    TestTrue(TEXT("Tower test target overlaps attack range"),
        Tower->FindComponentByClass<USphereComponent>()->IsOverlappingActor(Enemy));
    AdvanceTime(1.2f);
    TestTrue(TEXT("Tower attack forwards burn settings to its projectile"), Enemy->IsBurning());
    FireAtEnemy(Enemy->GetMaxHp(), 1.0f);
    TestFalse(TEXT("Lethal impact kills the enemy"), Enemy->IsAlive());

    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}

#endif
