#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "../Enemy/Enemy.h"
#include "../Enemy/EnemyPath.h"
#include "../TowerBase.h"
#include "../TowerProjectile.h"
#include "../TowerSandWall.h"
#include "../TowerSummoner.h"
#include "GameState/T10GameStateBase.h"
#include "GameMode/T10GameModeBase.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Components/SphereComponent.h"
#include "Components/SplineComponent.h"
#include "Components/WidgetComponent.h"
#include "EngineUtils.h"
#include "UObject/UnrealType.h"
#include "Camera/CameraActor.h"
#include "PaperFlipbook.h"
#include "PaperFlipbookComponent.h"
#include "PaperSpriteComponent.h"
#include "Paper2DModule.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEnemyFootAlignmentTest, "Team10.Combat.EnemyFootAlignment",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FEnemyFootAlignmentTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    World->SetGameInstance(NewObject<UGameInstance>(GEngine));
    FURL URL;
    URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
    World->SetGameMode(URL);
    World->InitializeActorsForPlay(URL);
    World->BeginPlay();

    constexpr const TCHAR* EnemyNames[] = {
        TEXT("Skeleton"), TEXT("Slime"), TEXT("Wolf"), TEXT("Orc"),
        TEXT("Elite_Skeleton"), TEXT("Elite_Slime"), TEXT("Elite_Wolf"), TEXT("Elite_Orc"),
        TEXT("King_Skeleton"), TEXT("King_Slime"), TEXT("King_Wolf"), TEXT("King_Orc"),
        TEXT("Boss_Griffin"), TEXT("Boss_Dragon")
    };
    TOptional<double> SkeletonFootHeight;
    for (const TCHAR* Name : EnemyNames)
    {
        const FString AssetPath = FString::Printf(TEXT("/Game/Enemy/BP/%s.%s_C"), Name, Name);
        UClass* EnemyClass = LoadClass<AEnemy>(nullptr, *AssetPath);
        if (!TestNotNull(FString::Printf(TEXT("%s class"), Name), EnemyClass))
        {
            continue;
        }
        AEnemy* Enemy = World->SpawnActor<AEnemy>(EnemyClass);
        UPaperFlipbookComponent* Sprite = Enemy ? Enemy->FindComponentByClass<UPaperFlipbookComponent>() : nullptr;
        if (!TestNotNull(FString::Printf(TEXT("%s sprite"), Name), Sprite) || !Sprite->GetFlipbook())
        {
            AddError(FString::Printf(TEXT("%s has no flipbook"), Name));
            continue;
        }
        const double FootHeight = Sprite->GetFlipbook()->GetRenderBounds()
            .TransformBy(Sprite->GetComponentTransform()).GetBox().Min.Z - Enemy->GetActorLocation().Z;
        if (!SkeletonFootHeight.IsSet())
        {
            SkeletonFootHeight = FootHeight;
        }
        AddInfo(FString::Printf(TEXT("ENEMY_FOOT %s %.3f"), Name, FootHeight));
        TestTrue(FString::Printf(TEXT("%s matches the skeleton foot height"), Name),
            FMath::IsNearlyEqual(FootHeight, SkeletonFootHeight.GetValue(), 0.1));
        Enemy->Destroy();
    }
    return true;
}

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
    FVector SpriteNormal = Tower->GetTowerSprite()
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
    Enemy->ApplySlow(1.0f, 0.25f);
    TestEqual(TEXT("A full slow stops movement"), Enemy->GetEffectiveMoveSpeed(), 0.0f);
    AdvanceTime(0.3f);
    TestTrue(TEXT("Movement resumes with the underlying slow after the stop expires"),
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

    const FVector EmptySlot = Location + FVector(400.0, 0.0, 0.0);
    const FVector OtherSlot = Location + FVector(800.0, 0.0, 0.0);
    DeferredTower->SetActorLocation(OtherSlot);
    TestFalse(TEXT("Dropping at the same location does not relocate"), Tower->TryRelocate(Location, 5));
    TestTrue(TEXT("Placed tower can move to an empty slot"), Tower->TryRelocate(EmptySlot, 5));
    TestTrue(TEXT("Moving keeps the tower placed"), Tower->IsPlaced());
    TestFalse(TEXT("Locked tower cannot move again three waves later"), Tower->TryRelocate(Location, 8));
    TestFalse(TEXT("Swap cannot move a locked tower"), DeferredTower->TryRelocate(EmptySlot, 8, Tower));
    TestTrue(TEXT("Rejected swap preserves both locations"),
        Tower->GetActorLocation().Equals(EmptySlot) && DeferredTower->GetActorLocation().Equals(OtherSlot));
    TestTrue(TEXT("Swap is allowed four waves after a move"), Tower->TryRelocate(OtherSlot, 9, DeferredTower));
    TestTrue(TEXT("Successful swap exchanges both locations"),
        Tower->GetActorLocation().Equals(OtherSlot) && DeferredTower->GetActorLocation().Equals(EmptySlot));
    TestFalse(TEXT("Swap locks the source tower"), Tower->CanRelocate(12));
    TestFalse(TEXT("Swap locks the destination tower"), DeferredTower->CanRelocate(12));
    TestTrue(TEXT("Both towers unlock four waves after a swap"), Tower->CanRelocate(13) && DeferredTower->CanRelocate(13));

    UClass* FireTowerClass = LoadClass<ATowerBase>(nullptr, TEXT("/Game/Tower/BP/Legend/FireTower.FireTower_C"));
    if (TestNotNull(TEXT("Legendary fire tower class"), FireTowerClass))
    {
        const FVector FireTowerLocation(5000.0, 0.0, 0.0);
        const FTransform TargetTransform(FireTowerLocation + FVector(150.0, 0.0, 0.0));
        AEnemy* DurableTarget = World->SpawnActorDeferred<AEnemy>(AEnemy::StaticClass(), TargetTransform);
        FindFProperty<FFloatProperty>(AEnemy::StaticClass(), TEXT("MaxHp"))
            ->SetPropertyValue_InContainer(DurableTarget, 100000.0f);
        DurableTarget->FinishSpawning(TargetTransform);

        ATowerBase* FireTower = World->SpawnActor<ATowerBase>(FireTowerClass, FireTowerLocation, FRotator::ZeroRotator);
        if (TestNotNull(TEXT("Legendary fire tower"), FireTower))
        {
            FireTower->ConfirmPlacement();
            TArray<UPaperSpriteComponent*> Sprites;
            FireTower->GetComponents(Sprites);
            auto CountVisibleProjectiles = [&Sprites, FireTower]()
            {
                return Sprites.FilterByPredicate([FireTower](const UPaperSpriteComponent* Component)
                {
                    return Component != FireTower->GetTowerSprite() && Component->IsVisible();
                }).Num();
            };
            TestEqual(TEXT("Legendary tower starts with four visible projectiles"), CountVisibleProjectiles(), 4);
            for (const int32 Remaining : {3, 2, 1, 4})
            {
                AdvanceTime(FireTower->GetEffectiveAttackInterval());
                TestEqual(TEXT("Each attack consumes one projectile and the last refills all"),
                    CountVisibleProjectiles(), Remaining);
            }
        }
    }

    World->DestroyWorld(false);
    GEngine->DestroyWorldContext(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTowerResummonTest, "Team10.Combat.Resummon",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTowerResummonTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    World->SetGameInstance(NewObject<UGameInstance>(GEngine));
    FURL URL;
    URL.AddOption(TEXT("game=/Script/Team10.T10GameModeBase"));
    World->SetGameMode(URL);
    World->InitializeActorsForPlay(URL);
    World->BeginPlay();

    AT10GameStateBase* GameState = World->GetGameState<AT10GameStateBase>();
    ATowerSummoner* Summoner = World->SpawnActor<ATowerSummoner>();
    if (!TestNotNull(TEXT("Game state"), GameState) || !TestNotNull(TEXT("Summoner"), Summoner))
    {
        return false;
    }
    GameState->Phase = ET10GamePhase::Preparing;
    for (const FName PoolName : {FName(TEXT("NormalTowers")), FName(TEXT("RareTowers")),
        FName(TEXT("EpicTowers")), FName(TEXT("LegendaryTowers"))})
    {
        const FArrayProperty* PoolProperty = FindFProperty<FArrayProperty>(ATowerSummoner::StaticClass(), PoolName);
        if (!TestNotNull(TEXT("Rarity pool property"), PoolProperty))
        {
            return false;
        }
        FScriptArrayHelper Pool(PoolProperty, PoolProperty->ContainerPtrToValuePtr<void>(Summoner));
        const int32 Index = Pool.AddValue();
        CastFieldChecked<FClassProperty>(PoolProperty->Inner)->SetObjectPropertyValue(Pool.GetRawPtr(Index), ATowerBase::StaticClass());
    }

    // Reset the random sequence before each attempt to exercise exact outcome boundaries.
    const auto SeedRoll = [](int32 ResummonRoll)
    {
        for (int32 Seed = 1; Seed <= 10000; ++Seed)
        {
            FMath::RandInit(Seed);
            const bool bMatches = ResummonRoll == 0 ? FMath::FRand() >= 0.4f : FMath::RandRange(1, 100) == ResummonRoll;
            if (bMatches)
            {
                FMath::RandInit(Seed);
                return true;
            }
        }
        return false;
    };

    if (!TestTrue(TEXT("Seed for a normal summon"), SeedRoll(0)))
    {
        return false;
    }
    ATowerBase* Tower = Summoner->SummonTower(FTransform::Identity);
    if (!TestNotNull(TEXT("Normal summon"), Tower))
    {
        return false;
    }
    TestTrue(TEXT("The summon starts at one star"), Summoner->LastSummonedRarity == ETowerSummonRarity::Normal);
    TestFalse(TEXT("Unplaced towers cannot be resummoned"), Summoner->CanResummonTower(*Tower));
    TestFalse(TEXT("Unplaced towers cannot be sold"), Tower->TrySell());
    Tower->ConfirmPlacement();
    const FVector Location(400.0, 0.0, 0.0);
    TestTrue(TEXT("Source tower starts a relocation cooldown"), Tower->TryRelocate(Location, 5));

    GameState->TrySpendMana(GameState->GetMana());
    GameState->AddMana(149);
    TestNull(TEXT("Insufficient mana prevents a reroll"), Summoner->TryResummonTower(*Tower));
    TestEqual(TEXT("A rejected reroll leaves mana intact"), GameState->GetMana(), 149);
    GameState->AddMana(1);
    if (!TestTrue(TEXT("Seed for downgrade boundary"), SeedRoll(15)))
    {
        return false;
    }
    TestTrue(TEXT("A downgrade keeps a one-star tower"), Summoner->TryResummonTower(*Tower) == Tower);
    TestEqual(TEXT("Keeping the tower costs 150 mana"), GameState->GetMana(), 0);

    for (const int32 Roll : {41, 15, 91, 90})
    {
        GameState->AddMana(ATowerSummoner::ResummonManaCost);
        if (!TestTrue(TEXT("Seed for grade change"), SeedRoll(Roll)))
        {
            return false;
        }
        ATowerBase* Result = Summoner->TryResummonTower(*Tower);
        if (!TestNotNull(TEXT("A grade change returns a replacement"), Result))
        {
            return false;
        }
        TestTrue(TEXT("A grade change replaces the original tower"), Result != Tower && !IsValid(Tower));
        TestTrue(TEXT("The replacement is placed in the same spot"), Result->IsPlaced() && Result->GetActorLocation().Equals(Location));
        TestFalse(TEXT("Resummoning preserves the relocation cooldown"), Result->CanRelocate(8));
        TestEqual(TEXT("A replacement costs exactly 150 mana"), GameState->GetMana(), 0);
        Tower = Result;
    }
    TestFalse(TEXT("A four-star tower has no resummon action"), Summoner->CanResummonTower(*Tower));
    GameState->AddMana(ATowerSummoner::ResummonManaCost);
    TestNull(TEXT("The highest grade rejects a reroll"), Summoner->TryResummonTower(*Tower));
    TestEqual(TEXT("The highest grade is not charged"), GameState->GetMana(), ATowerSummoner::ResummonManaCost);

    const int32 SellLimit = AT10GameStateBase::MaxMana - ATowerSummoner::SellManaRefund;
    GameState->AddMana(SellLimit + 1 - GameState->GetMana());
    TestFalse(TEXT("A sale cannot overflow mana"), Tower->TrySell());
    TestEqual(TEXT("A rejected sale leaves mana intact"), GameState->GetMana(), SellLimit + 1);
    if (!TestTrue(TEXT("A rejected sale leaves the tower intact"), IsValid(Tower)))
    {
        return false;
    }
    GameState->TrySpendMana(1);
    TestTrue(TEXT("A sale can fill mana exactly"), Tower->TrySell());
    TestFalse(TEXT("Selling removes the tower"), IsValid(Tower));
    TestFalse(TEXT("A sold tower cannot be sold again"), Tower->TrySell());
    TestEqual(TEXT("Selling refunds mana once"), GameState->GetMana(),
        AT10GameStateBase::MaxMana);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTowerElementalImpactTest, "Team10.Combat.ElementalImpact",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTowerElementalImpactTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    World->SetGameInstance(NewObject<UGameInstance>(GEngine));
    FURL URL;
    URL.AddOption(TEXT("game=/Script/Engine.GameModeBase"));
    World->SetGameMode(URL);
    World->InitializeActorsForPlay(URL);
    World->BeginPlay();

    AEnemyPath* Path = World->SpawnActor<AEnemyPath>();
    const auto SpawnEnemy = [World, Path](float Distance, float Lateral = 0.0f)
    {
        FActorSpawnParameters Options;
        Options.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AEnemy* Enemy = World->SpawnActor<AEnemy>(FVector(Distance, Lateral, 0), FRotator::ZeroRotator, Options);
        Enemy->SetPath(Path, Distance);
        return Enemy;
    };
    const auto Fire = [World](AEnemy& Enemy, ETowerImpact Impact)
    {
        const FTransform Transform(Enemy.GetActorLocation());
        ATowerProjectile* Projectile = World->SpawnActorDeferred<ATowerProjectile>(ATowerProjectile::StaticClass(),
            Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        Projectile->InitializeProjectile(&Enemy, 10.0f, nullptr);
        Projectile->SetImpact(Impact);
        if (Impact == ETowerImpact::Area)
        {
            Projectile->InitializeSlow(0.4f, 1.0f, 1.0f);
            Projectile->InitializeBurn(5.0f, 1.0f, 1.0f);
        }
        Projectile->FinishSpawning(Transform);
        Projectile->Tick(0.0f);
        return Projectile;
    };

    AEnemy* Primary = SpawnEnemy(1000.0f);
    AEnemy* Nearby = SpawnEnemy(1000.0f, 120.0f);
    AEnemy* Outside = SpawnEnemy(1000.0f, 260.0f);
    Fire(*Primary, ETowerImpact::Area);
    for (AEnemy* Enemy : {Primary, Nearby})
    {
        TestEqual(TEXT("Area damage reaches targets inside the circle"), Enemy->GetCurrentHp(), Enemy->GetMaxHp() - 10.0f);
        TestEqual(TEXT("Area slow reaches targets inside the circle"), Enemy->GetCurrentSlowRatio(), 0.4f);
        TestTrue(TEXT("Area burn reaches targets inside the circle"), Enemy->IsBurning());
    }
    TestEqual(TEXT("Enemy outside the circle takes no damage"), Outside->GetCurrentHp(), Outside->GetMaxHp());
    TestFalse(TEXT("Enemy outside the circle does not burn"), Outside->IsBurning());

    AEnemy* Ahead = SpawnEnemy(1100.0f);
    AEnemy* Followers[] = {SpawnEnemy(900.0f), SpawnEnemy(800.0f), SpawnEnemy(700.0f),
        SpawnEnemy(600.0f), SpawnEnemy(500.0f)};
    AEnemy* OtherPath = SpawnEnemy(950.0f);
    OtherPath->SetPath(World->SpawnActor<AEnemyPath>(), 950.0f);
    ATowerProjectile* Bolt = Fire(*Primary, ETowerImpact::LightningChain);
    TestEqual(TEXT("First follower is unstunned until the bolt reaches it"), Followers[0]->GetCurrentSlowRatio(), 0.0f);
    Bolt->Tick(0.03f);
    TestTrue(TEXT("The bolt zigzags laterally near the ground"), FMath::Abs(Bolt->GetActorLocation().Y) > 10.0);
    Bolt->Tick(0.10f);
    TestEqual(TEXT("First follower is stunned on contact"), Followers[0]->GetCurrentSlowRatio(), 1.0f);
    TestEqual(TEXT("Second follower still waits for contact"), Followers[1]->GetCurrentSlowRatio(), 0.0f);
    for (int32 Index = 1; Index < 4; ++Index)
    {
        Bolt->Tick(0.13f);
        TestEqual(TEXT("Subsequent followers are stunned in route order"), Followers[Index]->GetCurrentSlowRatio(), 1.0f);
        TestEqual(TEXT("Chained stun does not deal direct damage"), Followers[Index]->GetCurrentHp(), Followers[Index]->GetMaxHp());
    }
    TestEqual(TEXT("The fifth follower is outside the chain limit"), Followers[4]->GetCurrentSlowRatio(), 0.0f);
    TestEqual(TEXT("The chain never hits ahead of the initial enemy"), Ahead->GetCurrentSlowRatio(), 0.0f);
    TestEqual(TEXT("The chain stays on the same path"), OtherPath->GetCurrentSlowRatio(), 0.0f);

    FVector FirstWallExtent;
    const float Lifetimes[] = {3.0f, 6.0f, 10.0f};
    for (int32 Tier = 1; Tier <= 3; ++Tier)
    {
        ATowerSandWall* Wall = World->SpawnActor<ATowerSandWall>();
        Wall->Build(*Path, 500.0f, Tier);
        TestEqual(TEXT("Sand wall has the lifetime of its tier"), Wall->GetLifeSpan(), Lifetimes[Tier - 1]);
        TestTrue(TEXT("Enemies stop before crossing a sand wall"), Path->LimitMovement(300.0f, 600.0f) < 500.0f);
        TestEqual(TEXT("Enemies past the wall keep moving"), Path->LimitMovement(510.0f, 600.0f), 600.0f);
        FVector Origin;
        FVector Extent;
        TArray<AActor*> Attached;
        Wall->GetAttachedActors(Attached);
        ATowerBase* Castle = Attached.IsEmpty() ? nullptr : Cast<ATowerBase>(Attached[0]);
        if (Tier == 3 && !TestNotNull(TEXT("Tier three summons a real castle tower"), Castle))
        {
            return false;
        }
        const auto ReadWallBounds = [&]()
        {
            if (Castle)
            {
                const FBoxSphereBounds Bounds = Castle->GetTowerVisual()->Bounds;
                Origin = Bounds.Origin;
                Extent = Bounds.BoxExtent;
            }
            else
            {
                Wall->GetActorBounds(false, Origin, Extent);
            }
        };
        ReadWallBounds();
        TestTrue(TEXT("Sand wall starts below ground"), Origin.Z + Extent.Z < 0.0);
        Wall->Tick(0.40f);
        ReadWallBounds();
        TestTrue(TEXT("Sand wall rises to ground level"), FMath::IsNearlyZero(Origin.Z - Extent.Z, 0.5));
        if (Castle)
        {
            TestTrue(TEXT("The temporary castle can attack after rising"), Castle->IsPlaced() && Castle->GetEffectiveAttackDamage() > 0.0f);
            TestFalse(TEXT("The temporary castle cannot be moved"), Castle->CanRelocate(100));
        }
        if (Tier == 1)
        {
            FirstWallExtent = Extent;
        }
        else
        {
            TestTrue(TEXT("Wall tiers have identical external dimensions"), FirstWallExtent.Equals(Extent, 0.5));
        }
        Wall->Tick(Lifetimes[Tier - 1] - 0.45f);
        ReadWallBounds();
        TestTrue(TEXT("Sand wall sinks before expiring"), Origin.Z - Extent.Z < -50.0);
        Wall->Destroy();
        TestEqual(TEXT("The route opens when the wall is gone"), Path->LimitMovement(300.0f, 600.0f), 600.0f);
    }

    UClass* MageClass = LoadClass<ATowerBase>(nullptr,
        TEXT("/Game/Tower/BP/Normal/NormalMagicianTower.NormalMagicianTower_C"));
    if (!TestNotNull(TEXT("Mage tower Blueprint"), MageClass))
    {
        return false;
    }
    AEnemyPath* MagePath = World->SpawnActor<AEnemyPath>();
    MagePath->Spline->SetSplinePoints({FVector(2400, 0, 0), FVector(3600, 0, 0)}, ESplineCoordinateSpace::World);
    AEnemy* FirstOnRoute = SpawnEnemy(2870.0f);
    AEnemy* SecondOnRoute = SpawnEnemy(3130.0f);
    AEnemy* AwayFromRoute = SpawnEnemy(3000.0f, 245.0f);
    FirstOnRoute->SetPath(MagePath, 470.0f);
    SecondOnRoute->SetPath(MagePath, 730.0f);
    for (AEnemy* Enemy : {FirstOnRoute, SecondOnRoute, AwayFromRoute})
    {
        Enemy->SetActorTickEnabled(false);
    }
    AwayFromRoute->SetActorLocation(FVector(3000.0f, -245.0f, 0.0f));
    ATowerBase* Mage = World->SpawnActor<ATowerBase>(MageClass, FVector(3000.0f, 185.0f, 0.0f), FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("Mage tower"), Mage))
    {
        return false;
    }
    Mage->ConfirmPlacement();
    UPaperSpriteComponent* Orb = FindObjectFast<UPaperSpriteComponent>(Mage, TEXT("AttackPreviewSprite"));
    if (!TestNotNull(TEXT("Retained magic projectile component"), Orb))
    {
        return false;
    }
    for (int32 Frame = 0; Frame < 180; ++Frame)
    {
        ++GFrameCounter;
        World->Tick(LEVELTICK_All, 0.025f);
        if (FirstOnRoute->GetCurrentHp() < FirstOnRoute->GetMaxHp() &&
            SecondOnRoute->GetCurrentHp() < SecondOnRoute->GetMaxHp())
        {
            break;
        }
    }
    TestFalse(TEXT("The retained magic projectile is hidden"), Orb->IsVisible());
    TestEqual(TEXT("First route enemy takes one hit"), FirstOnRoute->GetCurrentHp(),
        FirstOnRoute->GetMaxHp() - Mage->GetEffectiveAttackDamage());
    TestEqual(TEXT("Second route enemy takes one hit"), SecondOnRoute->GetCurrentHp(),
        SecondOnRoute->GetMaxHp() - Mage->GetEffectiveAttackDamage());
    TestEqual(TEXT("The laser leaves enemies off its route unharmed"), AwayFromRoute->GetCurrentHp(), AwayFromRoute->GetMaxHp());
    TestFalse(TEXT("The mage sweeps without spawning projectiles"), static_cast<bool>(TActorIterator<ATowerProjectile>(World)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSlimeSandWallTest, "Team10.Combat.SlimeSandWall",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSlimeSandWallTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Test world"), World))
    {
        return false;
    }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    World->SetGameInstance(NewObject<UGameInstance>(GEngine));
    FURL URL;
    URL.AddOption(TEXT("game=/Script/Team10.T10GameModeBase"));
    World->SetGameMode(URL);
    World->InitializeActorsForPlay(URL);
    World->BeginPlay();

    AEnemyPath* Path = World->SpawnActor<AEnemyPath>();
    Path->Spline->SetSplinePoints({FVector::ZeroVector, FVector(1600, 0, 0)}, ESplineCoordinateSpace::World);
    ATowerSandWall* Wall = World->SpawnActor<ATowerSandWall>();
    Wall->Build(*Path, 800.0f, 1);
    const float StopDistance = Path->LimitMovement(0.0f, 1600.0f);
    UClass* KingClass = LoadClass<AEnemy>(nullptr, TEXT("/Game/Enemy/BP/King_Slime.King_Slime_C"));
    if (!TestNotNull(TEXT("King slime class"), KingClass))
    {
        return false;
    }
    const FTransform Transform(FVector(StopDistance, 0, 0));
    AEnemy* King = World->SpawnActorDeferred<AEnemy>(KingClass, Transform, nullptr, nullptr,
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!TestNotNull(TEXT("King slime"), King))
    {
        return false;
    }
    King->SetPath(Path, StopDistance);
    King->FinishSpawning(Transform);
    FDamageEvent Damage;
    King->TakeDamage(King->GetMaxHp(), Damage, nullptr, nullptr);

    TArray<float> OffspringDistances;
    for (TActorIterator<AEnemy> Enemy(World); Enemy; ++Enemy)
    {
        if (*Enemy != King && Enemy->IsAlive() && Enemy->GetPath() == Path)
        {
            const float Distance = Enemy->GetPathDistance();
            TestTrue(TEXT("Offspring cannot spawn past the sand wall"), Distance <= StopDistance + UE_KINDA_SMALL_NUMBER);
            OffspringDistances.AddUnique(Distance);
        }
    }
    TestEqual(TEXT("All three offspring spread out before the wall"), OffspringDistances.Num(), 3);
    Wall->Destroy();

    UClass* LowClass = LoadClass<ATowerBase>(nullptr, TEXT("/Game/Tower/BP/Normal/NormalCastle.NormalCastle_C"));
    UClass* HighClass = LoadClass<ATowerBase>(nullptr, TEXT("/Game/Tower/BP/Epic/EpicCastle.EpicCastle_C"));
    if (!TestNotNull(TEXT("Normal castle class"), LowClass) || !TestNotNull(TEXT("Epic castle class"), HighClass))
    {
        return false;
    }
    ATowerBase* Low = World->SpawnActor<ATowerBase>(LowClass, FVector(800, -250, 0), FRotator::ZeroRotator);
    ATowerBase* High = World->SpawnActor<ATowerBase>(HighClass, FVector(800, 250, 0), FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("Normal castle"), Low) || !TestNotNull(TEXT("Epic castle"), High))
    {
        return false;
    }
    Low->ConfirmPlacement();
    High->ConfirmPlacement();
    World->GetAuthGameMode<AT10GameModeBase>()->RequestStartWave();
    for (TActorIterator<AEnemy> It(World); It; ++It)
    {
        It->Destroy();
    }
    for (int32 Frame = 0; Frame < 150; ++Frame)
    {
        Low->Tick(0.05f);
    }
    const UWidgetComponent* Gauge = FindObjectFast<UWidgetComponent>(Low, TEXT("SandChargeGauge"));
    if (TestNotNull(TEXT("The castle has a charge widget component"), Gauge))
    {
        TestTrue(TEXT("The charge widget is rendered in world space"), Gauge->GetWidgetSpace() == EWidgetSpace::World);
        TestEqual(TEXT("The charge widget has a fixed draw size"), Gauge->GetDrawSize(), FVector2D(14.0, 140.0));
        TestTrue(TEXT("The charge widget has Slate content"), Gauge->GetSlateWidget().IsValid());
    }
    const FFloatProperty* DisplayCharge = FindFProperty<FFloatProperty>(ATowerBase::StaticClass(), TEXT("DisplayedSandCharge"));
    TestTrue(TEXT("The sand gauge is half full after 7.5 seconds"),
        FMath::IsNearlyEqual(DisplayCharge->GetPropertyValue_InContainer(Low), 7.5f, 0.001f));
    Low->Tick(7.5f);
    TestTrue(TEXT("A delayed frame does not instantly fill the sand gauge"),
        FMath::IsNearlyEqual(DisplayCharge->GetPropertyValue_InContainer(Low), 7.6f, 0.001f));
    High->Tick(15.0f);
    TestFalse(TEXT("A charged castle holds its wall until an enemy appears"), static_cast<bool>(TActorIterator<ATowerSandWall>(World)));
    AEnemy* Incoming = World->SpawnActor<AEnemy>(FVector(800, 0, 0), FRotator::ZeroRotator);
    Incoming->SetPath(Path, 800.0f);
    AEnemy* Farther = World->SpawnActor<AEnemy>(FVector(1100, 0, 0), FRotator::ZeroRotator);
    Farther->SetPath(Path, 1100.0f);
    AEnemy* OutOfRange = World->SpawnActor<AEnemy>(FVector(1550, 0, 0), FRotator::ZeroRotator);
    OutOfRange->SetPath(Path, 1550.0f);
    Low->Tick(0.1f);
    High->Tick(0.1f);
    int32 WallCount = 0;
    for (TActorIterator<ATowerSandWall> It(World); It; ++It)
    {
        ++WallCount;
        TestTrue(TEXT("The higher tier builds the shared wall"), It->GetOwner() == High);
        TestEqual(TEXT("The shared wall combines both durations"), It->GetLifeSpan(), 13.0f);
        const FVector WallLocation = It->GetActorLocation();
        TestTrue(TEXT("The wall is in front of the farthest reachable enemy"),
            WallLocation.X > Farther->GetActorLocation().X && WallLocation.X < OutOfRange->GetActorLocation().X);
        TestTrue(TEXT("The wall stays inside the builder's effective range"),
            FVector::DistSquaredXY(WallLocation, High->GetActorLocation()) <= FMath::Square(High->GetEffectiveAttackRadius()));
    }
    TestEqual(TEXT("Facing castles produce one wall"), WallCount, 1);
    return true;
}

#endif
