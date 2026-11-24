#include "GameMode/T10GameModeBase.h"
#include "Components/LightComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/TargetPoint.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "../../TowerBase.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "GameState/T10GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Controller/T10PlayerController.h"
#include "GameInstance/T10GameInstance.h"

namespace
{
	constexpr float NightGlowUpdateInterval = 0.04f;

	struct FStageLighting
	{
		FText DisplayName;
		double SunPitch;
		double SunYawOffset;
		FLinearColor SunColor;
		float SunIntensityScale;
		float SkyIntensityScale;
	};

	FStageLighting GetStageOneLighting(ET10TimeOfDay TimeOfDay)
	{
		switch (TimeOfDay)
		{
		case ET10TimeOfDay::Morning:
			return {NSLOCTEXT("T10TimeOfDay", "Morning", "아침"), -67.0, 0.0,
				FLinearColor(0.94f, 0.98f, 1.0f), 0.64f, 0.82f};
		case ET10TimeOfDay::Dawn: // Existing data-table row used for the night preset.
			return {NSLOCTEXT("T10TimeOfDay", "Night", "밤"), -32.0, 125.0,
				FLinearColor(0.48f, 0.62f, 1.0f), 0.32f, 1.65f};
		default:
			return {NSLOCTEXT("T10TimeOfDay", "Noon", "점심"), -27.0, -55.0,
				FLinearColor(1.0f, 0.82f, 0.64f), 0.85f, 0.97f};
		}
	}

	void ApplyStageOneLighting(UWorld& World, const FStageLighting& Lighting)
	{
		for (TActorIterator<ADirectionalLight> It(&World); It; ++It)
		{
			ULightComponent* Sun = It->GetLightComponent();
			if (!Sun || !Sun->IsUsedAsAtmosphereSunLight() || Sun->GetAtmosphereSunLightIndex() != 0)
			{
				continue;
			}

			Sun->SetMobility(EComponentMobility::Movable);
			const double Yaw = It->GetActorRotation().Yaw + Lighting.SunYawOffset;
			It->SetActorRotation(FRotator(Lighting.SunPitch, Yaw, 0.0));
			Sun->SetLightColor(Lighting.SunColor, false);
			Sun->SetIntensity(Sun->Intensity * Lighting.SunIntensityScale);
			break;
		}

		for (TActorIterator<ASkyLight> It(&World); It; ++It)
		{
			if (USkyLightComponent* Sky = It->GetLightComponent())
			{
				Sky->SetMobility(EComponentMobility::Movable);
				Sky->SetIntensity(Sky->Intensity * Lighting.SkyIntensityScale);
				Sky->RecaptureSky();
			}
		}
	}
}

void AT10GameModeBase::AddNightPlacementLighting()
{
	// Target points are hidden in game, so the visible components need a separate owner.
	AActor* VisualOwner = GetWorld()->SpawnActor<AActor>();
	if (!VisualOwner)
	{
		return;
	}
	const FName FireflyEmissiveParameter(TEXT("Emissive"));
	UMaterialInstanceDynamic* SoftFireflyMaterial = nullptr;
	for (TActorIterator<ATargetPoint> It(GetWorld()); It; ++It)
	{
		ATargetPoint* PlacementPoint = *It;
		FNightPlacementGlow& Glow = NightPlacementGlows.AddDefaulted_GetRef();
		Glow.PlacementPoint = PlacementPoint;
		if (NightFireflyEffect)
		{
			UParticleSystemComponent* Fireflies = NewObject<UParticleSystemComponent>(VisualOwner);
			VisualOwner->AddInstanceComponent(Fireflies);
			Fireflies->SetupAttachment(PlacementPoint->GetRootComponent());
			Fireflies->SetRelativeLocation(FVector(0.0, 0.0, 24.0));
			Fireflies->SetTemplate(NightFireflyEffect);
			Fireflies->SetAutoActivate(false);
			Fireflies->RegisterComponent();
			if (!SoftFireflyMaterial)
			{
				UMaterialInterface* Material = Fireflies->GetMaterial(0);
				float Emissive = 0.0f;
				if (Material && Material->GetScalarParameterValue(FMaterialParameterInfo(FireflyEmissiveParameter), Emissive))
				{
					SoftFireflyMaterial = UMaterialInstanceDynamic::Create(Material, VisualOwner);
					SoftFireflyMaterial->SetScalarParameterValue(FireflyEmissiveParameter, Emissive * 0.65f);
				}
			}
			if (SoftFireflyMaterial)
			{
				Fireflies->SetMaterial(0, SoftFireflyMaterial);
			}
			Glow.Fireflies = Fireflies;
		}
	}

	if (!NightPlacementGlows.IsEmpty())
	{
		GetWorldTimerManager().SetTimer(NightPlacementGlowTimerHandle, this,
			&AT10GameModeBase::UpdateNightPlacementLighting, NightGlowUpdateInterval, true);
	}
}

void AT10GameModeBase::UpdateNightPlacementLighting()
{
	TArray<FVector, TInlineAllocator<24>> OccupiedLocations;
	for (TActorIterator<ATowerBase> It(GetWorld()); It; ++It)
	{
		if (It->IsPlaced() && !It->IsActorBeingDestroyed())
		{
			OccupiedLocations.Add(It->GetActorLocation());
		}
	}

	for (FNightPlacementGlow& Glow : NightPlacementGlows)
	{
		const ATargetPoint* PlacementPoint = Glow.PlacementPoint.Get();
		if (!PlacementPoint)
		{
			continue;
		}

		const FVector Location = PlacementPoint->GetActorLocation();
		const bool bOccupied = OccupiedLocations.ContainsByPredicate([&Location](const FVector& Other)
		{
			return FVector::DistSquaredXY(Location, Other) < FMath::Square(60.0);
		});
		const float Target = bOccupied ? 0.0f : 1.0f;
		const float PreviousAmount = Glow.Amount;
		const float TransitionDuration = bOccupied ? 0.38f : 0.55f;
		Glow.Amount = PreviousAmount < 0.0f ? Target : FMath::FInterpConstantTo(Glow.Amount, Target, NightGlowUpdateInterval, 1.0f / TransitionDuration);
		if (PreviousAmount == Glow.Amount)
		{
			continue;
		}
		const float Opacity = FMath::SmoothStep(0.0f, 1.0f, Glow.Amount);
		if (UParticleSystemComponent* Fireflies = Glow.Fireflies.Get())
		{
			constexpr float FireflyScale = 0.55f;
			Fireflies->SetRelativeScale3D(FVector(FMath::Lerp(0.85f, FireflyScale, Opacity)));
			if (PreviousAmount <= 0.0f && Glow.Amount > 0.0f)
			{
				Fireflies->SetVisibility(true);
				Fireflies->ActivateSystem(true);
			}
			else if (Glow.Amount == 0.0f)
			{
				Fireflies->SetVisibility(false);
				Fireflies->DeactivateSystem();
			}
		}
	}
}

AT10GameModeBase::AT10GameModeBase()
{
	GameStateClass = AT10GameStateBase::StaticClass();
	PlayerControllerClass = AT10PlayerController::StaticClass();
	DefaultPawnClass = nullptr;

	static ConstructorHelpers::FObjectFinder<UParticleSystem> FireflyEffect(
		TEXT("/Game/Realistic_Starter_VFX_Pack_Vol2/Particles/Environment/P_Fireflies.P_Fireflies"));
	NightFireflyEffect = FireflyEffect.Object;

	static ConstructorHelpers::FObjectFinder<USoundWave> Battle(
		TEXT("/Game/Team10/Audio/BGM_PixelBossEntrance.BGM_PixelBossEntrance"));
	static ConstructorHelpers::FObjectFinder<USoundWave> MidBoss(
		TEXT("/Game/Team10/Audio/BGM_PixelDefense.BGM_PixelDefense"));
	static ConstructorHelpers::FObjectFinder<USoundWave> Clear(
		TEXT("/Game/Team10/Audio/SFX_StageClear.SFX_StageClear"));
	static ConstructorHelpers::FObjectFinder<USoundWave> Defeat(
		TEXT("/Game/Team10/Audio/SFX_GameOver.SFX_GameOver"));
	BattleMusic = Battle.Object;
	MidBossMusic = MidBoss.Object;
	ClearSound = Clear.Object;
	DefeatSound = Defeat.Object;
}

void AT10GameModeBase::BeginPlay()
{
	Super::BeginPlay();

	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

	GS->OnPhaseChanged.AddDynamic(this, &AT10GameModeBase::HandlePhaseChanged);

	CurrentStageId = ResolveStageId();
	UE_LOG(LogTemp, Log, TEXT("Stage: %s"), *CurrentStageId.ToString());
	// TODO: DataTable 생기면 StageId로 행 찾아서 Init 값 대체

	GS->InitWave(MaxWave);
	SetupTimeOfDay();
	GS->InitBaseHP(InitialBaseHP);
	GS->InitMana(InitialMana);
	GS->SetRemainingEnemyCount(0);
	const UT10GameInstance* Instance = GetGameInstance<UT10GameInstance>();
	if (!Instance || !Instance->IsStageEntryPending())
	{
		StartStagePhase();
	}
}

void AT10GameModeBase::StartStagePhase()
{
	if (AT10GameStateBase* GS = GetGameState<AT10GameStateBase>(); GS && GS->GetPhase() == ET10GamePhase::None)
	{
		GS->SetPhase(bAugmentAtStart ? ET10GamePhase::AugmentSelect : ET10GamePhase::Preparing);
	}
}

void AT10GameModeBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopStageMusic();
	if (IsValid(ResultMusicComponent))
	{
		ResultMusicComponent->Stop();
	}
	GetWorldTimerManager().ClearTimer(AutoWaveStartTimerHandle);
	GetWorldTimerManager().ClearTimer(ManaRegenTimerHandle);
	GetWorldTimerManager().ClearTimer(NightPlacementGlowTimerHandle);
	Super::EndPlay(EndPlayReason);
}

// May also be called manually to skip the preparation countdown.
void AT10GameModeBase::RequestStartWave()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || GS->GetPhase() != ET10GamePhase::Preparing)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(AutoWaveStartTimerHandle);
	bIsSpawnFinished = false;
	GS->SetRemainingEnemyCount(0);
	GS->SetWave(GS->GetCurrentWave() + 1);
	GS->MarkWaveStart();
	GS->SetPhase(ET10GamePhase::InWave);
}

// 증강 선택 완료 시
// UI 연결 필요
void AT10GameModeBase::CompleteAugmentSelect()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || GS->GetPhase() != ET10GamePhase::AugmentSelect)
	{
		return;
	}

	GS->SetPhase(ET10GamePhase::Preparing);
}

void AT10GameModeBase::UpdateWaveMusic(bool bContainsBoss)
{
	const AT10GameStateBase* State = GetGameState<AT10GameStateBase>();
	if (!State || State->GetPhase() != ET10GamePhase::InWave)
	{
		return;
	}

	const int32 Wave = State->GetCurrentWave();
	const bool bBossWave = bContainsBoss && (Wave == 15 || Wave == 30);
	PlayStageMusic(bBossWave && MidBossMusic ? MidBossMusic.Get() : BattleMusic.Get());
}

void AT10GameModeBase::PlayStageMusic(USoundWave* Track)
{
	if (!Track || (CurrentMusic == Track && IsValid(StageMusicComponent) && StageMusicComponent->IsPlaying()))
	{
		return;
	}

	UAudioComponent* Next = UGameplayStatics::CreateSound2D(this, Track);
	if (!Next)
	{
		return;
	}

	if (IsValid(StageMusicComponent))
	{
		StageMusicComponent->FadeOut(0.45f, 0.0f);
	}
	Track->bLooping = true;
	Next->bIsUISound = true;
	if (UT10GameInstance* Instance = GetGameInstance<UT10GameInstance>())
	{
		Instance->ConfigureMusic(*Next, *Track);
	}
	Next->FadeIn(0.45f, 0.36f);
	CurrentMusic = Track;
	StageMusicComponent = Next;
	UE_LOG(LogTemp, Log, TEXT("Stage music: %s"), *GetNameSafe(Track));
}

void AT10GameModeBase::StopStageMusic(float FadeSeconds)
{
	if (IsValid(StageMusicComponent))
	{
		if (FadeSeconds > 0.0f)
		{
			StageMusicComponent->FadeOut(FadeSeconds, 0.0f);
		}
		else
		{
			StageMusicComponent->Stop();
		}
	}
	StageMusicComponent = nullptr;
	CurrentMusic = nullptr;
}

void AT10GameModeBase::FadeOutResultMusic(float Duration)
{
	if (IsValid(ResultMusicComponent))
	{
		ResultMusicComponent->FadeOut(Duration, 0.0f);
	}
}

void AT10GameModeBase::FadeOutMusicForTravel(float Duration)
{
	StopStageMusic(Duration);
	FadeOutResultMusic(Duration);
}

void AT10GameModeBase::PlayStageResult(bool bVictory)
{
	StopStageMusic(0.4f);
	UT10GameInstance* Instance = GetGameInstance<UT10GameInstance>();
	USoundWave* Track = Instance ? Instance->GetMenuTrack() : nullptr;
	if (Track)
	{
		Track->bLooping = true;
		ResultMusicComponent = UGameplayStatics::CreateSound2D(this, Track);
		if (ResultMusicComponent)
		{
			ResultMusicComponent->bIsUISound = true;
			Instance->ConfigureMusic(*ResultMusicComponent, *Track);
			ResultMusicComponent->SetPitchMultiplier(bVictory ? 1.0f : 0.8f);
			ResultMusicComponent->FadeIn(bVictory ? 0.9f : 1.6f, 0.32f);
			UE_LOG(LogTemp, Log, TEXT("Result music: %s"), *GetNameSafe(Track));
		}
	}
	USoundWave* Sound = bVictory ? ClearSound.Get() : DefeatSound.Get();
	if (UAudioComponent* Result = UGameplayStatics::CreateSound2D(this, Sound, 0.55f))
	{
		Result->bIsUISound = true;
		Result->Play();
		UE_LOG(LogTemp, Log, TEXT("Stage result audio: %s"), *GetNameSafe(Sound));
	}
}

void AT10GameModeBase::NotifyEnemySpawned()
{
	NotifyWaveEnemiesScheduled(1);
}

void AT10GameModeBase::NotifyWaveEnemiesScheduled(int64 Count)
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || GS->GetPhase() != ET10GamePhase::InWave || Count <= 0)
	{
		return;
	}

	const int32 Remaining = GS->GetRemainingEnemyCount();
	GS->SetRemainingEnemyCount(Remaining + static_cast<int32>(FMath::Min<int64>(Count, MAX_int32 - Remaining)));
}

// 적 스폰 끝났을 때 => 스폰 끝났다는 것을 체크, 웨이브 클리어 됐는지 확인
// 적 연결 필요
void AT10GameModeBase::NotifySpawnFinished()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || GS->GetPhase() != ET10GamePhase::InWave)
	{
		return;
	}

	bIsSpawnFinished = true;
	CheckWaveClear();
}

// 적을 죽였을 때 => 남아 있는 적 - 1, 웨이브 클리어 됐는지 확인
// 적 연결 필요
void AT10GameModeBase::NotifyEnemyKilled(int32 RewardMana)
{
	ResolveEnemyKill(RewardMana, 1);
}

void AT10GameModeBase::ResolveEnemyKill(int32 RewardMana, int32 ResolvedCount)
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || GS->GetPhase() != ET10GamePhase::InWave)
	{
		return;
	}

	GS->SetRemainingEnemyCount(GS->GetRemainingEnemyCount() - ResolvedCount);
	GrantKillMana(RewardMana);
	CheckWaveClear();
}

// 적 처치 시 마나 지급
void AT10GameModeBase::GrantKillMana(int32 BaseReward)
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || BaseReward <= 0)
	{
		return;
	}

	const int32 FinalRewardMana = FMath::RoundToInt(BaseReward * GS->GetKillManaMultiplier());
	GS->AddMana(FinalRewardMana);
}

// 적이 본진에 도달했을 때
// 적 연결 필요
void AT10GameModeBase::NotifyEnemyReachedBase(int32 Damage)
{
	ResolveEnemyAtBase(Damage, 1);
}

void AT10GameModeBase::ResolveEnemyAtBase(int32 Damage, int32 ResolvedCount)
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || GS->GetPhase() != ET10GamePhase::InWave)
	{
		return;
	}

	GS->SetRemainingEnemyCount(GS->GetRemainingEnemyCount() - ResolvedCount);
	GS->SetBaseHP(GS->GetBaseHP() - FMath::Max(0, Damage));

	// 패배 체크가 클리어 체크보다 먼저
	if (GS->GetBaseHP() <= 0)
	{
		ApplyGameSpeed(1.0f);
		GS->SetPhase(ET10GamePhase::Defeat);
		return;
	}

	CheckWaveClear();
}

// 웨이브가 클리어 됐는지 확인
void AT10GameModeBase::CheckWaveClear()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

	if (bIsSpawnFinished && GS->GetRemainingEnemyCount() == 0)
	{
		HandleWaveCleared();
	}
}

// 웨이브 클리어 핸들
void AT10GameModeBase::HandleWaveCleared()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

	GS->AddMana(WaveClearMana);

	const int32 ClearedWave = GS->GetCurrentWave();

	if (ClearedWave >= GS->GetMaxWave())
	{
		ApplyGameSpeed(1.0f);
		GS->SetPhase(ET10GamePhase::Victory);
	}
	else if (IsAugmentWave(ClearedWave))
	{
		GS->SetPhase(ET10GamePhase::AugmentSelect);
	}
	else
	{
		GS->SetPhase(ET10GamePhase::Preparing);
	}
}

bool AT10GameModeBase::IsAugmentWave(int32 Wave)const
{
	return AugmentWaves.Contains(Wave);
}

// 게임 배속 기능
// UI 연결 필요
void AT10GameModeBase::RequestToggleGameSpeed()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || IsGameOverPhase(GS->GetPhase()))
	{
		return;
	}

	const float CurrentSpeed = GS->GetGameSpeed();
	if (FMath::IsNearlyEqual(CurrentSpeed, 1.0f))
	{
		ApplyGameSpeed(FastGameSpeed);
	}
	else if (FMath::IsNearlyEqual(CurrentSpeed, FastGameSpeed))
	{
		ApplyGameSpeed(4.0f);
	}
	else
	{
		ApplyGameSpeed(1.0f);
	}
}

// 게임 정지 기능
// UI 연결 필요
void AT10GameModeBase::RequestTogglePause()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS || IsGameOverPhase(GS->GetPhase()))
	{
		return;
	}

	const bool bNewPaused = !GS->GetIsPaused();
	UGameplayStatics::SetGamePaused(this, bNewPaused);
	GS->SetPaused(bNewPaused);
}

// 게임 속도 적용 로직
void AT10GameModeBase::ApplyGameSpeed(float NewSpeed)
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

	UGameplayStatics::SetGlobalTimeDilation(this, NewSpeed);
	GS->SetGameSpeed(NewSpeed); 

	UE_LOG(LogTemp, Log, TEXT("GameSpeed: %.1f (TimeDilation: %.1f)"),
		NewSpeed, UGameplayStatics::GetGlobalTimeDilation(this));
}

// 게임 종료 결과 상태
bool AT10GameModeBase::IsGameOverPhase(ET10GamePhase Phase) const
{
	return Phase == ET10GamePhase::None || IsGameResultPhase(Phase);
}


FName AT10GameModeBase::ResolveStageId() const
{
	const UT10GameInstance* GI = GetGameInstance<UT10GameInstance>();
	if (GI && !GI->GetSelectedStageId().IsNone())
	{
		return GI->GetSelectedStageId();
	}
	
	// 메뉴를 안 거치고 인게임 레벨을 바로 PIE 한 경우
	return DefaultStageId;
}

// 날씨 기능 
void AT10GameModeBase::SetupTimeOfDay()
{
	AT10GameStateBase* GS = GetGameState<AT10GameStateBase>();
	if (!GS)
	{
		return;
	}

	ET10TimeOfDay Selected = ForcedTimeOfDay;
	if (Selected == ET10TimeOfDay::None)
	{
		const int32 Min = static_cast<int32>(ET10TimeOfDay::Morning);
		const int32 Max = static_cast<int32>(ET10TimeOfDay::Dawn);
		Selected = static_cast<ET10TimeOfDay>(FMath::RandRange(Min, Max));
	}

	FT10TimeOfDayData Data;
	if (TimeOfDayTable)
	{
		const FName RowName(*StaticEnum<ET10TimeOfDay>()->GetNameStringByValue(static_cast<int64>(Selected)));
		if (const FT10TimeOfDayData* Row = TimeOfDayTable->FindRow<FT10TimeOfDayData>(RowName, TEXT("SetupTimeOfDay")))
		{
			Data = *Row;
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("TimeOfDay Row No: %s"), *RowName.ToString());
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("TimeOfDayTable Undesignate"));
	}

	if (UGameplayStatics::GetCurrentLevelName(this) == TEXT("L_Stage1"))
	{
		const FStageLighting Lighting = GetStageOneLighting(Selected);
		Data.DisplayName = Lighting.DisplayName;
		ApplyStageOneLighting(*GetWorld(), Lighting);
		if (Selected == ET10TimeOfDay::Dawn)
		{
			AddNightPlacementLighting();
		}
	}

	GS->SetTimeOfDay(Selected, Data);
	UE_LOG(LogTemp, Log, TEXT("TimeOfDay: %s"), *StaticEnum<ET10TimeOfDay>()->GetNameStringByValue(static_cast<int64>(Selected)));

}

// 단계 변경 시 마력 충전 타이머 On/Off
void AT10GameModeBase::HandlePhaseChanged(ET10GamePhase NewPhase, ET10GamePhase OldPhase)
{
	GetWorldTimerManager().ClearTimer(AutoWaveStartTimerHandle);
	if (NewPhase == ET10GamePhase::AugmentSelect || NewPhase == ET10GamePhase::Preparing)
	{
		PlayStageMusic(BattleMusic);
	}
	if (NewPhase == ET10GamePhase::Preparing)
	{
		// Defer the transition so all phase listeners finish before InWave fires.
		GetWorldTimerManager().SetTimer(
			AutoWaveStartTimerHandle, this, &AT10GameModeBase::RequestStartWave,
			FMath::Max(0.01f, AutoWaveStartDelay), false);
	}

	if (NewPhase == ET10GamePhase::InWave)
	{
		GetWorldTimerManager().SetTimer(
			ManaRegenTimerHandle, this, &AT10GameModeBase::HandleManaRegenTick, 1.0f, true
		);
	}
	else
	{
		GetWorldTimerManager().ClearTimer(ManaRegenTimerHandle);
	}

	if (NewPhase == ET10GamePhase::Victory)
	{
		if (UT10GameInstance* GI = GetGameInstance<UT10GameInstance>())
		{
			GI->RecordStageResult(CurrentStageId,
				UT10GameInstance::CalculateStageStars(GetGameState<AT10GameStateBase>()->GetBaseHP()));
		}
	}

	if (IsGameResultPhase(NewPhase))
	{
		PlayStageResult(NewPhase == ET10GamePhase::Victory);
		UWorld* World = GetWorld();
		if (APlayerController* Player = World->GetFirstPlayerController())
		{
			Player->SetPause(true);
		}
		GetGameState<AT10GameStateBase>()->SetPaused(World->IsPaused());
	}
}

// 1초마다 마력 충전
void AT10GameModeBase::HandleManaRegenTick()
{
	if (ManaPerSecond <= 0)
	{
		return;
	}

	
	if (AT10GameStateBase * GS = GetGameState<AT10GameStateBase>())
	{
		GS->AddMana(ManaPerSecond);
	}
}
