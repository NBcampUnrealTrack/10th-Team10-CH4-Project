#include "Stats/T10StageStatsSubsystem.h"
#include "GameState/T10GameStateBase.h"
#include "../../Enemy/Enemy.h"
#include "Engine/World.h"

void UT10StageStatsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (AT10GameStateBase* GS = InWorld.GetGameState<AT10GameStateBase>())
	{
		LastMana = GS->GetMana();
		GS->OnManaChanged.AddDynamic(this, &UT10StageStatsSubsystem::HandleManaChanged);
	}

	ActorSpawnedHandle = InWorld.AddOnActorSpawnedHandler(
		FOnActorSpawned::FDelegate::CreateUObject(this, &UT10StageStatsSubsystem::HandleActorSpawned));
}

void UT10StageStatsSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
	}

	Super::Deinitialize();
}

bool UT10StageStatsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UT10StageStatsSubsystem::HandleManaChanged(int32 CurrentMana)
{
	const AT10GameStateBase* GS = GetWorld() ? GetWorld()->GetGameState<AT10GameStateBase>() : nullptr;

	// 시작 마력 설정(단계 None)은 얻은 마력으로 세지 않음
	if (GS && GS->GetPhase() != ET10GamePhase::None && CurrentMana > LastMana)
	{
		ManaEarned += CurrentMana - LastMana;
	}
	LastMana = CurrentMana;
}

void UT10StageStatsSubsystem::HandleActorSpawned(AActor* SpawnedActor)
{
	if (AEnemy* Enemy = Cast<AEnemy>(SpawnedActor))
	{
		Enemy->OnDestroyed.AddUniqueDynamic(this, &UT10StageStatsSubsystem::HandleEnemyDestroyed);
	}
}

void UT10StageStatsSubsystem::HandleEnemyDestroyed(AActor* DestroyedActor)
{
	// 체력이 남은 채 사라진 적은 본진 도달이나 레벨 종료
	const AEnemy* Enemy = Cast<AEnemy>(DestroyedActor);
	if (Enemy && Enemy->GetCurrentHp() <= 0.0f)
	{
		++EnemiesKilled;
	}
}
