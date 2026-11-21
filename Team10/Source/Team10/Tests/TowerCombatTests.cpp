#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "../Enemy/Enemy.h"
#include "../TowerBase.h"
#include "../TowerProjectile.h"
#include "../TowerSummoner.h"
#include "GameState/T10GameStateBase.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Components/SphereComponent.h"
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

#endif
