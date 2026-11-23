#include "Feedback/T10TowerFeedbackSubsystem.h"
#include "Feedback/T10TowerFX.h"
#include "Feedback/T10TowerLogWidget.h"
#include "Feedback/T10SummonFlashWidget.h"
#include "Blueprint/SlateBlueprintLibrary.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "../../TowerBase.h"
#include "../../TowerSummoner.h"
#include "Components/AudioComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr int32 SampleRate = 44100;
	constexpr int32 LowestStar = 1;
	constexpr int32 HighestStar = 4;

	struct FParticleEffect
	{
		const TCHAR* Path = nullptr;
		float Scale = 1.0f;
		// 이 시간 뒤 새 입자 생성을 멈춤
		float StopAfter = 1.0f;
		// 타워 바닥 기준 높이
		float Height = 0.0f;
		bool bPointUp = false;
	};

	// 효과음을 이루는 음 하나
	struct FTone
	{
		float StartTime = 0.0f;
		float Frequency = 440.0f;
		float Length = 0.3f;
		float Volume = 0.3f;
		// 0보다 크면 시작 주파수에서 이 값으로 미끄러짐 (쿵 소리)
		float EndFrequency = 0.0f;
		bool bNoise = false;
	};

	// 음계 (Hz)
	constexpr float NoteC5 = 523.25f;
	constexpr float NoteE5 = 659.25f;
	constexpr float NoteG5 = 783.99f;
	constexpr float NoteB5 = 987.77f;
	constexpr float NoteC6 = 1046.50f;
	constexpr float NoteE6 = 1318.51f;
	constexpr float NoteG6 = 1567.98f;
	constexpr float NoteC7 = 2093.00f;
	constexpr float NoteE7 = 2637.02f;
	constexpr float NoteG7 = 3135.96f;

	// 등급이 높을수록 음이 많고 길어진다
	TArray<FTone> GetSummonTones(int32 Star)
	{
		switch (Star)
		{
		case 1:
			return { { 0.0f, NoteE5, 0.25f, 0.35f } };
		case 2:
			return { { 0.0f, NoteE5, 0.22f, 0.3f }, { 0.08f, NoteB5, 0.35f, 0.3f } };
		case 3:
			return {
				{ 0.0f, NoteC5, 0.3f, 0.25f }, { 0.08f, NoteE5, 0.3f, 0.25f }, { 0.16f, NoteG5, 0.55f, 0.3f },
				{ 0.16f, NoteG6, 0.5f, 0.08f } };
		default:
			return {
				{ 0.0f, NoteC5, 0.3f, 0.22f }, { 0.09f, NoteE5, 0.3f, 0.22f }, { 0.18f, NoteG5, 0.3f, 0.22f },
				{ 0.27f, NoteC6, 1.0f, 0.3f }, { 0.27f, NoteC5, 1.2f, 0.15f }, { 0.27f, NoteG5, 1.2f, 0.12f },
				{ 0.27f, NoteE6, 0.9f, 0.08f },
				{ 0.45f, NoteC7, 0.25f, 0.07f }, { 0.55f, NoteE7, 0.25f, 0.06f }, { 0.65f, NoteG7, 0.3f, 0.06f } };
		}
	}

	// 재소환 하락: 음이 내려가며 처지는 '띠로리' 소리
	TArray<FTone> GetDowngradeTones()
	{
		return {
			{ 0.0f, 392.00f, 0.28f, 0.3f, 370.0f },
			{ 0.0f, 396.00f, 0.28f, 0.1f, 374.0f },
			{ 0.22f, 311.13f, 0.28f, 0.3f, 293.0f },
			{ 0.22f, 314.00f, 0.28f, 0.1f, 296.0f },
			{ 0.44f, 261.63f, 0.7f, 0.32f, 196.0f },
			{ 0.44f, 264.00f, 0.7f, 0.1f, 198.0f },
			{ 0.44f, 90.0f, 0.35f, 0.3f, 50.0f },
			{ 0.44f, 0.0f, 0.12f, 0.08f, 0.0f, true } };
	}

	// 재소환 유지: 같은 음이 두 번 울리는 담담한 '뚜둥' 소리
	TArray<FTone> GetKeepTones()
	{
		return {
			{ 0.0f, 0.0f, 0.18f, 0.06f, 0.0f, true },
			{ 0.05f, NoteG5, 0.16f, 0.25f },
			{ 0.2f, NoteG5, 0.4f, 0.28f },
			{ 0.2f, NoteC5, 0.4f, 0.12f } };
	}

	// 바닥에 내려놓는 '쿵' 소리
	TArray<FTone> GetPlaceTones()
	{
		return {
			{ 0.0f, 160.0f, 0.2f, 0.6f, 55.0f },
			{ 0.0f, 0.0f, 0.06f, 0.15f, 0.0f, true },
			{ 0.02f, NoteC6, 0.08f, 0.05f } };
	}

	TArray<int16> RenderTones(const TArray<FTone>& Tones)
	{
		float TotalLength = 0.0f;
		for (const FTone& Tone : Tones)
		{
			TotalLength = FMath::Max(TotalLength, Tone.StartTime + Tone.Length);
		}

		TArray<float> Mix;
		Mix.SetNumZeroed(FMath::CeilToInt(TotalLength * SampleRate) + 1);

		FRandomStream Noise(1234);
		for (const FTone& Tone : Tones)
		{
			const int32 StartSample = FMath::FloorToInt(Tone.StartTime * SampleRate);
			const int32 SampleCount = FMath::CeilToInt(Tone.Length * SampleRate);
			float Phase = 0.0f;

			for (int32 Index = 0; Index < SampleCount && StartSample + Index < Mix.Num(); ++Index)
			{
				const float Time = static_cast<float>(Index) / SampleRate;
				const float Progress = Time / Tone.Length;

				// 짧게 올라갔다가 부드럽게 사라지는 소리 모양
				const float Attack = FMath::Min(1.0f, Time / 0.005f);
				const float Envelope = Attack * FMath::Exp(-5.0f * Progress) * (1.0f - Progress);

				float Sample = 0.0f;
				if (Tone.bNoise)
				{
					Sample = Noise.FRandRange(-1.0f, 1.0f);
				}
				else
				{
					const float Frequency = Tone.EndFrequency > 0.0f
						? FMath::Lerp(Tone.Frequency, Tone.EndFrequency, Progress)
						: Tone.Frequency;
					Phase += 2.0f * PI * Frequency / SampleRate;

					// 배음을 조금 섞어 종소리처럼
					Sample = FMath::Sin(Phase);
					if (Tone.EndFrequency <= 0.0f)
					{
						Sample += 0.25f * FMath::Sin(2.0f * Phase) + 0.08f * FMath::Sin(3.0f * Phase);
					}
				}

				Mix[StartSample + Index] += Sample * Envelope * Tone.Volume;
			}
		}

		TArray<int16> Pcm;
		Pcm.SetNumUninitialized(Mix.Num());
		for (int32 Index = 0; Index < Mix.Num(); ++Index)
		{
			Pcm[Index] = static_cast<int16>(FMath::Clamp(Mix[Index], -1.0f, 1.0f) * 32000.0f);
		}
		return Pcm;
	}

	// 배치될 때 타워 위에 뜨는 이름표 글자
	FText GetTowerName(const ATowerBase* Tower)
	{
		TInlineComponentArray<UWidgetComponent*> WidgetComponents(Tower);
		for (const UWidgetComponent* WidgetComponent : WidgetComponents)
		{
			const TSharedPtr<SWidget> SlateWidget = WidgetComponent->GetSlateWidget();
			if (SlateWidget.IsValid() && SlateWidget->GetType() == TEXT("STextBlock"))
			{
				return StaticCastSharedPtr<STextBlock>(SlateWidget)->GetText();
			}
		}
		return FText::GetEmpty();
	}

	// 사용하는 VFX 팩 (필요한 파일만 프로젝트에 가져옴)
	// Realistic Starter VFX Pack Vol 2 (Cascade): 불꽃, 연기, 부스러기
	// Absorption FX (Niagara): 색깔별로 에너지가 빨려 드는 이펙트
	#define T10_REALISTIC_VFX(Name) TEXT("/Game/Realistic_Starter_VFX_Pack_Vol2/Particles/") TEXT(Name)
	#define T10_ABSORPTION_VFX(Color) TEXT("/Game/AbsorbtionFX/FX/NS_Absorption_") TEXT(Color) TEXT(".NS_Absorption_") TEXT(Color)

	// 칸별로 기본 연출 위에 더할 파티클
	TArray<FParticleEffect> GetParticleEffects(ET10TowerFeedbackEvent Event, int32 Star)
	{
		switch (Event)
		{
		case ET10TowerFeedbackEvent::Summon:
		case ET10TowerFeedbackEvent::Resummon:
			// 등급 색: ★1 흰색, ★2 파랑, ★3 보라, ★4 노랑(금)
			switch (Star)
			{
			case 1:		return {};
			case 2:		return { { T10_ABSORPTION_VFX("Blue"), 0.6f, 1.6f, 60.0f } };
			case 3:		return {
							{ T10_ABSORPTION_VFX("Purple"), 0.8f, 1.8f, 70.0f },
							{ T10_REALISTIC_VFX("Sparks/P_Sparks_A.P_Sparks_A"), 0.8f, 0.8f, 60.0f } };
			default:	return {
							{ T10_ABSORPTION_VFX("Yellow"), 1.0f, 2.4f, 80.0f },
							{ T10_REALISTIC_VFX("Sparks/P_Sparks_C.P_Sparks_C"), 1.0f, 1.0f, 60.0f },
							{ T10_REALISTIC_VFX("Sparks/P_Embers_A.P_Embers_A"), 1.0f, 1.6f, 20.0f } };
			}

		case ET10TowerFeedbackEvent::Place:
		case ET10TowerFeedbackEvent::Move:
			return { { T10_REALISTIC_VFX("Hit/P_Concrete.P_Concrete"), 0.6f, 0.5f, 5.0f, true } };

		case ET10TowerFeedbackEvent::Downgrade:
			return {
				{ T10_ABSORPTION_VFX("Black"), 0.6f, 1.6f, 60.0f },
				{ T10_REALISTIC_VFX("Smoke/P_Smoke_A.P_Smoke_A"), 0.6f, 1.2f, 10.0f } };

		case ET10TowerFeedbackEvent::Keep:
			return { { T10_ABSORPTION_VFX("Teal"), 0.4f, 1.0f, 60.0f } };
		}
		return {};
	}

	#undef T10_REALISTIC_VFX
	#undef T10_ABSORPTION_VFX

	FString MakeStars(int32 Star)
	{
		return FString::ChrN(FMath::Clamp(Star, LowestStar, HighestStar), TEXT('★'));
	}

	FString GetEffectClassPath(ET10TowerFeedbackEvent Event, int32 Star)
	{
		FString AssetName = TEXT("BP_TowerPlaceFX");
		if (Event == ET10TowerFeedbackEvent::Summon || Event == ET10TowerFeedbackEvent::Resummon)
		{
			AssetName = FString::Printf(TEXT("BP_TowerSummonFX_%d"), Star);
		}
		else if (Event == ET10TowerFeedbackEvent::Downgrade)
		{
			AssetName = TEXT("BP_TowerDowngradeFX");
		}
		else if (Event == ET10TowerFeedbackEvent::Keep)
		{
			AssetName = TEXT("BP_TowerKeepFX");
		}
		return FString::Printf(TEXT("%s/%s.%s_C"), T10TowerFeedback::EffectFolder, *AssetName, *AssetName);
	}
}

void UT10TowerFeedbackSubsystem::PrecacheLegendaryEffects(AActor& Host)
{
	constexpr ET10TowerFeedbackEvent Event = ET10TowerFeedbackEvent::Summon;
	if (UObject* DesignedEffect = LoadOptionalAsset(GetEffectClassPath(Event, HighestStar)))
	{
		PreloadedLegendaryAssets.Add(DesignedEffect);
		return;
	}

	if (UMaterialInterface* Material = AT10TowerFX::PrecacheGlow(Host))
	{
		PreloadedLegendaryAssets.Add(Material);
	}
	for (const FParticleEffect& Entry : GetParticleEffects(Event, HighestStar))
	{
		if (UObject* Asset = LoadOptionalAsset(Entry.Path))
		{
			PreloadedLegendaryAssets.Add(Asset);
			if (UNiagaraSystem* Niagara = Cast<UNiagaraSystem>(Asset))
			{
#if WITH_EDITOR
				Niagara->WaitForCompilationComplete(true, false);
#endif
				Niagara->PrecachePSOs();
			}
		}
	}
}

void UT10TowerFeedbackSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	ActorSpawnedHandle = InWorld.AddOnActorSpawnedHandler(
		FOnActorSpawned::FDelegate::CreateUObject(this, &UT10TowerFeedbackSubsystem::HandleActorSpawned));

	// 레벨에 처음부터 놓인 타워도 재소환, 이동 판단을 위해 기록
	for (TActorIterator<ATowerBase> It(&InWorld); It; ++It)
	{
		if (It->IsPlaced())
		{
			TrackPlacedTower(*It, FindTowerStar(*It));
		}
	}
}

void UT10TowerFeedbackSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
	}

	SpawnedTowers.Empty();
	PendingTowers.Empty();
	UnrevealedTowers.Empty();
	PlacedTowers.Empty();
	RemovedTowers.Empty();
	LogWidget = nullptr;

	Super::Deinitialize();
}

void UT10TowerFeedbackSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	CheckSpawnedTowers();
	CheckPendingTowers();
	CheckPlacedTowers();

	// 오래된 재소환 기록 정리
	const double Now = GetWorld()->GetTimeSeconds();
	RemovedTowers.RemoveAll([Now](const FRemovedTower& Removed)
	{
		return Now - Removed.Time > T10TowerFeedback::ReplaceMatchTime;
	});
}

TStatId UT10TowerFeedbackSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UT10TowerFeedbackSubsystem, STATGROUP_Tickables);
}

bool UT10TowerFeedbackSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UT10TowerFeedbackSubsystem::NotifyResummonKept(ATowerBase* Tower)
{
	if (!IsValid(Tower))
	{
		return;
	}

	const FPlacedTower* Placed = PlacedTowers.Find(Tower);
	const int32 Star = Placed ? Placed->Star : FindTowerStar(Tower);
	PlayFeedback(ET10TowerFeedbackEvent::Keep, Tower, Star, Star);
}

void UT10TowerFeedbackSubsystem::AddLog(const FText& Message, FLinearColor Color)
{
	if (UT10TowerLogWidget* Widget = GetLogWidget())
	{
		Widget->AddLog(Message, Color);
	}
}

FLinearColor UT10TowerFeedbackSubsystem::GetStarColor(int32 Star)
{
	// 타워 이름표와 같은 색
	switch (Star)
	{
	case 2:		return FLinearColor(FColor::FromHex(TEXT("66B8FF")));
	case 3:		return FLinearColor(FColor::FromHex(TEXT("CE99FF")));
	case 4:		return FLinearColor(FColor::FromHex(TEXT("FFD66B")));
	default:	return FLinearColor::White;
	}
}

FText UT10TowerFeedbackSubsystem::GetStarName(int32 Star)
{
	switch (Star)
	{
	case 2:		return FText::FromString(TEXT("희귀"));
	case 3:		return FText::FromString(TEXT("에픽"));
	case 4:		return FText::FromString(TEXT("전설"));
	default:	return FText::FromString(TEXT("일반"));
	}
}

void UT10TowerFeedbackSubsystem::HandleActorSpawned(AActor* SpawnedActor)
{
	// 스폰 직후에는 등급과 위치가 아직 정해지지 않았으므로 다음 Tick에서 확인
	if (ATowerBase* Tower = Cast<ATowerBase>(SpawnedActor); Tower && !Tower->IsTemporarySandCastle())
	{
		SpawnedTowers.Add(Tower);
	}
}

void UT10TowerFeedbackSubsystem::CheckSpawnedTowers()
{
	TArray<TWeakObjectPtr<ATowerBase>> Towers = MoveTemp(SpawnedTowers);
	SpawnedTowers.Reset();

	for (const TWeakObjectPtr<ATowerBase>& WeakTower : Towers)
	{
		ATowerBase* Tower = WeakTower.Get();
		if (!IsValid(Tower) || Tower->IsActorBeingDestroyed())
		{
			continue;
		}

		const int32 Star = FindTowerStar(Tower);
		if (!Tower->IsPlaced())
		{
			// 소환: 플레이어가 배치할 때까지 기다림
			PendingTowers.Add(Tower);
			PlayFeedback(ET10TowerFeedbackEvent::Summon, Tower, Star);
			continue;
		}

		// 스폰과 동시에 배치됐으면 재소환으로 바뀐 타워
		const int32 OldStar = FindReplacedStar(Tower->GetActorLocation());
		ET10TowerFeedbackEvent Event = ET10TowerFeedbackEvent::Place;
		if (OldStar > Star)
		{
			Event = ET10TowerFeedbackEvent::Downgrade;
		}
		else if (OldStar > 0)
		{
			Event = ET10TowerFeedbackEvent::Resummon;
		}
		PlayFeedback(Event, Tower, Star, OldStar);
		TrackPlacedTower(Tower, Star);
	}
}

void UT10TowerFeedbackSubsystem::CheckPendingTowers()
{
	for (int32 Index = PendingTowers.Num() - 1; Index >= 0; --Index)
	{
		ATowerBase* Tower = PendingTowers[Index].Get();
		if (!IsValid(Tower) || Tower->IsActorBeingDestroyed())
		{
			// 배치 취소
			UnrevealedTowers.Remove(PendingTowers[Index]);
			PendingTowers.RemoveAt(Index);
			continue;
		}

		if (Tower->IsPlaced())
		{
			PendingTowers.RemoveAt(Index);
			const int32 Star = FindTowerStar(Tower);
			PlayFeedback(ET10TowerFeedbackEvent::Place, Tower, Star);
			TrackPlacedTower(Tower, Star);
		}
	}
}

void UT10TowerFeedbackSubsystem::CheckPlacedTowers()
{
	for (auto It = PlacedTowers.CreateIterator(); It; ++It)
	{
		ATowerBase* Tower = It.Key().Get();
		if (!IsValid(Tower))
		{
			It.RemoveCurrent();
			continue;
		}

		// 웨이브 사이에 타워를 옮긴 경우
		const FVector Location = Tower->GetActorLocation();
		if (FVector::DistSquared2D(Location, It.Value().Location) > FMath::Square(T10TowerFeedback::MoveThreshold))
		{
			It.Value().Location = Location;
			PlayFeedback(ET10TowerFeedbackEvent::Move, Tower, It.Value().Star);
		}
	}
}

void UT10TowerFeedbackSubsystem::TrackPlacedTower(ATowerBase* Tower, int32 Star)
{
	FPlacedTower& Placed = PlacedTowers.FindOrAdd(Tower);
	Placed.Star = Star;
	Placed.Location = Tower->GetActorLocation();
	Tower->OnDestroyed.AddUniqueDynamic(this, &UT10TowerFeedbackSubsystem::HandleTowerDestroyed);
}

void UT10TowerFeedbackSubsystem::HandleTowerDestroyed(AActor* DestroyedActor)
{
	ATowerBase* Tower = Cast<ATowerBase>(DestroyedActor);
	const FPlacedTower* Placed = Tower ? PlacedTowers.Find(Tower) : nullptr;
	if (!Placed)
	{
		return;
	}

	// 재소환이면 같은 자리에 새 타워가 곧 생기므로 잠시 기억
	FRemovedTower& Removed = RemovedTowers.AddDefaulted_GetRef();
	Removed.Star = Placed->Star;
	Removed.Location = Placed->Location;
	Removed.Time = GetWorld()->GetTimeSeconds();
	PlacedTowers.Remove(Tower);
}

int32 UT10TowerFeedbackSubsystem::FindReplacedStar(const FVector& Location)
{
	const float MaxDistanceSquared = FMath::Square(T10TowerFeedback::ReplaceMatchDistance);
	for (int32 Index = 0; Index < RemovedTowers.Num(); ++Index)
	{
		if (FVector::DistSquared2D(RemovedTowers[Index].Location, Location) <= MaxDistanceSquared)
		{
			const int32 OldStar = RemovedTowers[Index].Star;
			RemovedTowers.RemoveAt(Index);
			return OldStar;
		}
	}
	return 0;
}

// 소환기의 등급별 목록(차건우님 TowerSummoner)에서 타워 등급을 찾음
int32 UT10TowerFeedbackSubsystem::FindTowerStar(const ATowerBase* Tower) const
{
	static const FName PoolNames[] = {
		TEXT("NormalTowers"), TEXT("RareTowers"), TEXT("EpicTowers"), TEXT("LegendaryTowers") };

	const UClass* TowerClass = Tower->GetClass();
	for (TActorIterator<ATowerSummoner> It(GetWorld()); It; ++It)
	{
		for (int32 PoolIndex = 0; PoolIndex < UE_ARRAY_COUNT(PoolNames); ++PoolIndex)
		{
			const FArrayProperty* PoolProperty = FindFProperty<FArrayProperty>(ATowerSummoner::StaticClass(), PoolNames[PoolIndex]);
			const FObjectPropertyBase* ClassProperty = PoolProperty ? CastField<FObjectPropertyBase>(PoolProperty->Inner) : nullptr;
			if (!ClassProperty)
			{
				continue;
			}

			FScriptArrayHelper Pool(PoolProperty, PoolProperty->ContainerPtrToValuePtr<void>(*It));
			for (int32 Index = 0; Index < Pool.Num(); ++Index)
			{
				if (ClassProperty->GetObjectPropertyValue(Pool.GetRawPtr(Index)) == TowerClass)
				{
					return PoolIndex + LowestStar;
				}
			}
		}

		// 목록에 없으면 마지막 소환 등급 사용
		return static_cast<int32>(It->LastSummonedRarity) + LowestStar;
	}
	return LowestStar;
}

void UT10TowerFeedbackSubsystem::PlayFeedback(ET10TowerFeedbackEvent Event, ATowerBase* Tower, int32 Star, int32 OldStar)
{
	Star = FMath::Clamp(Star, LowestStar, HighestStar);

	if (Event == ET10TowerFeedbackEvent::Summon)
	{
		ShowSummonFlash(Star);
	}

	if (Event == ET10TowerFeedbackEvent::Summon && Tower->IsHidden())
	{
		// 소환 직후 타워가 숨겨져 있으면 이펙트는 처음 배치할 때 보여 줌
		UnrevealedTowers.Add(Tower);
	}
	else
	{
		SpawnEffect(Event, Tower, Star);
	}

	// 배치 먼지와 함께 등급별 소환 이펙트 (★1은 배치 먼지만, 소박하게)
	const bool bFirstPlacement = Event == ET10TowerFeedbackEvent::Place && UnrevealedTowers.Remove(Tower) > 0;
	if (bFirstPlacement && Star >= T10TowerFeedback::MinStarForPlaceSummonEffect)
	{
		SpawnEffect(ET10TowerFeedbackEvent::Resummon, Tower, Star);
	}

	PlaySound(Event, Star);

	FLinearColor LogColor = GetStarColor(Star);
	if (Event == ET10TowerFeedbackEvent::Move)
	{
		LogColor = FLinearColor(0.8f, 0.8f, 0.8f);
	}
	else if (Event == ET10TowerFeedbackEvent::Downgrade)
	{
		LogColor = FLinearColor(1.0f, 0.35f, 0.3f);
	}
	else if (Event == ET10TowerFeedbackEvent::Keep)
	{
		LogColor = FLinearColor(0.75f, 0.82f, 0.9f);
	}
	AddLog(MakeLogMessage(Event, Tower, Star, OldStar), LogColor);

	OnTowerFeedback.Broadcast(Event, Tower, Star);
}

void UT10TowerFeedbackSubsystem::SpawnEffect(ET10TowerFeedbackEvent Event, ATowerBase* Tower, int32 Star)
{
	UWorld* World = GetWorld();

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FTransform SpawnTransform(Tower->GetActorLocation());

	// 디자이너가 만든 이펙트 액터가 있으면 우선 사용
	const FString ClassPath = GetEffectClassPath(Event, Star);

	AActor* Effect = nullptr;
	if (UClass* DesignedClass = Cast<UClass>(LoadOptionalAsset(ClassPath)))
	{
		Effect = World->SpawnActor<AActor>(DesignedClass, SpawnTransform, SpawnParameters);
		if (Effect && Effect->GetLifeSpan() <= 0.0f)
		{
			Effect->SetLifeSpan(5.0f);
		}
	}
	else if (AT10TowerFX* BuiltInEffect = World->SpawnActor<AT10TowerFX>(AT10TowerFX::StaticClass(), SpawnTransform, SpawnParameters))
	{
		BuiltInEffect->Setup(Event, Star, GetStarColor(Star));
		Effect = BuiltInEffect;

		// 기본 연출 위에 VFX 팩 파티클을 더함
		SpawnParticles(Event, Tower, Star);
	}

	// 소환 직후 타워는 커서를 따라다니므로 이펙트도 붙여 둠
	if (Effect && Event == ET10TowerFeedbackEvent::Summon)
	{
		Effect->AttachToActor(Tower, FAttachmentTransformRules::KeepWorldTransform);
	}
}

void UT10TowerFeedbackSubsystem::SpawnParticles(ET10TowerFeedbackEvent Event, ATowerBase* Tower, int32 Star)
{
	UWorld* World = GetWorld();
	const FVector Location = Tower->GetActorLocation();

	const bool bAttach = Event == ET10TowerFeedbackEvent::Summon;

	for (const FParticleEffect& Entry : GetParticleEffects(Event, Star))
	{
		// 튀는 이펙트는 위쪽을 향하도록 세움
		const FRotator Rotation = Entry.bPointUp ? FRotator(90.0f, 0.0f, 0.0f) : FRotator::ZeroRotator;
		const FVector SpawnLocation = Location + FVector(0.0f, 0.0f, Entry.Height * T10TowerFeedback::ParticleScale);
		FVector Scale(Entry.Scale * T10TowerFeedback::ParticleScale);

		UFXSystemComponent* Particle = nullptr;
		UObject* Template = LoadOptionalAsset(Entry.Path);
		if (UNiagaraSystem* NiagaraTemplate = Cast<UNiagaraSystem>(Template))
		{
			Scale *= T10TowerFeedback::AbsorptionScale;
			Particle = bAttach
				? UNiagaraFunctionLibrary::SpawnSystemAttached(NiagaraTemplate, Tower->GetRootComponent(), NAME_None,
					SpawnLocation, Rotation, Scale, EAttachLocation::KeepWorldPosition, true, ENCPoolMethod::None)
				: UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, NiagaraTemplate, SpawnLocation, Rotation, Scale);
		}
		else if (UParticleSystem* CascadeTemplate = Cast<UParticleSystem>(Template))
		{
			Particle = bAttach
				? UGameplayStatics::SpawnEmitterAttached(CascadeTemplate, Tower->GetRootComponent(), NAME_None, SpawnLocation,
					Rotation, Scale, EAttachLocation::KeepWorldPosition)
				: UGameplayStatics::SpawnEmitterAtLocation(World, CascadeTemplate, SpawnLocation, Rotation, Scale);
		}

		if (!Particle)
		{
			continue;
		}

		// 계속 반복되는 이펙트도 잠시 뒤 새 입자 생성을 멈춤
		FTimerHandle StopHandle;
		World->GetTimerManager().SetTimer(StopHandle, FTimerDelegate::CreateWeakLambda(Particle, [Particle]()
		{
			if (UParticleSystemComponent* Cascade = Cast<UParticleSystemComponent>(Particle))
			{
				Cascade->bAutoDestroy = true;
			}
			else if (UNiagaraComponent* Niagara = Cast<UNiagaraComponent>(Particle))
			{
				Niagara->SetAutoDestroy(true);
			}
			Particle->Deactivate();
		}), Entry.StopAfter, false);

		// 수명이 무한인 입자(흡수 이펙트의 가운데 구슬 등)는 멈춰도 남으므로 강제로 제거
		FTimerHandle DestroyHandle;
		World->GetTimerManager().SetTimer(DestroyHandle, FTimerDelegate::CreateWeakLambda(Particle, [Particle]()
		{
			Particle->DestroyComponent();
		}), Entry.StopAfter + T10TowerFeedback::ParticleFadeTime, false);
	}
}

void UT10TowerFeedbackSubsystem::ShowSummonFlash(int32 Star)
{
	UWorld* World = GetWorld();
	APlayerController* PlayerController = World->GetFirstPlayerController();
	if (!PlayerController || !PlayerController->IsLocalController())
	{
		return;
	}

	// 화면에 떠 있는 위젯 중 HUD의 대기 칸이나 소환 버튼을 찾음
	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, UUserWidget::StaticClass(), true);

	const UWidget* Target = nullptr;
	for (const TCHAR* TargetName : T10TowerFeedback::SummonFlashTargets)
	{
		for (UUserWidget* Widget : Widgets)
		{
			const UWidget* Found = Widget ? Widget->GetWidgetFromName(TargetName) : nullptr;
			if (Found && Found->IsVisible() && !Found->GetCachedGeometry().GetLocalSize().IsNearlyZero())
			{
				Target = Found;
				break;
			}
		}
		if (Target)
		{
			break;
		}
	}
	if (!Target)
	{
		return;
	}

	const FGeometry& Geometry = Target->GetCachedGeometry();
	FVector2D PixelPosition;
	FVector2D ViewportPosition;
	USlateBlueprintLibrary::AbsoluteToViewport(World, Geometry.GetAbsolutePositionAtCoordinates(FVector2D(0.5f, 0.5f)),
		PixelPosition, ViewportPosition);

	UT10SummonFlashWidget* Flash = CreateWidget<UT10SummonFlashWidget>(PlayerController, UT10SummonFlashWidget::StaticClass());
	if (!Flash)
	{
		return;
	}

	// 버튼보다 조금 크게
	const FVector2D TargetSize = Geometry.GetLocalSize();
	const float FlashSize = FMath::Clamp(FMath::Max(TargetSize.X, TargetSize.Y) * 1.6f, 140.0f, 300.0f);

	Flash->Setup(Star, GetStarColor(Star));
	Flash->AddToViewport(7);
	Flash->SetAlignmentInViewport(FVector2D(0.5f, 0.5f));
	Flash->SetDesiredSizeInViewport(FVector2D(FlashSize));
	Flash->SetPositionInViewport(ViewportPosition, false);
}

void UT10TowerFeedbackSubsystem::PlaySound(ET10TowerFeedbackEvent Event, int32 Star)
{
	UWorld* World = GetWorld();
	const bool bSummonSound = Event == ET10TowerFeedbackEvent::Summon || Event == ET10TowerFeedbackEvent::Resummon;

	// 디자이너가 만든 효과음이 있으면 우선 사용
	const bool bDowngrade = Event == ET10TowerFeedbackEvent::Downgrade;
	const bool bKeep = Event == ET10TowerFeedbackEvent::Keep;
	FString AssetName = bSummonSound ? FString::Printf(TEXT("SFX_TowerSummon_%d"), Star) : FString(TEXT("SFX_TowerPlace"));
	if (bDowngrade)
	{
		AssetName = TEXT("SFX_TowerDowngrade");
	}
	else if (bKeep)
	{
		AssetName = TEXT("SFX_TowerKeep");
	}
	const FString SoundPath = FString::Printf(TEXT("%s/%s.%s"), T10TowerFeedback::SoundFolder, *AssetName, *AssetName);
	const bool bPlaceSound = Event == ET10TowerFeedbackEvent::Place || Event == ET10TowerFeedbackEvent::Move;
	const float Volume = T10TowerFeedback::SoundVolume * (bPlaceSound ? T10TowerFeedback::PlaceSoundBoost : 1.0f);

	if (USoundBase* DesignedSound = Cast<USoundBase>(LoadOptionalAsset(SoundPath)))
	{
		UGameplayStatics::PlaySound2D(World, DesignedSound, Volume);
		return;
	}

	// 없으면 코드로 만든 소리
	const FName ToneKey(*AssetName);
	const TArray<int16>* Pcm = ToneCache.Find(ToneKey);
	if (!Pcm)
	{
		TArray<FTone> Tones = bSummonSound ? GetSummonTones(Star) : GetPlaceTones();
		if (bDowngrade)
		{
			Tones = GetDowngradeTones();
		}
		else if (bKeep)
		{
			Tones = GetKeepTones();
		}
		Pcm = &ToneCache.Add(ToneKey, RenderTones(Tones));
	}

	PlayPcm(*Pcm, Volume);
}

enum class UT10TowerFeedbackSubsystem::ECombatSound : uint8
{
	Hit, Archer, Magician, Castle, Fire, Ice, Lightning, Wind
};

void UT10TowerFeedbackSubsystem::PlayEnemyHitSound()
{
	PlayCombatSound(ECombatSound::Hit);
}

void UT10TowerFeedbackSubsystem::PlayTowerAttackSound(ETowerAttackStyle Style, FName TowerClass)
{
	static const TMap<FName, ECombatSound> TowerSounds = {
		{TEXT("NormalAcherTower_C"), ECombatSound::Archer},
		{TEXT("RareArcherTower_C"), ECombatSound::Archer},
		{TEXT("EpicArcherTower_C"), ECombatSound::Archer},
		{TEXT("NormalMagicianTower_C"), ECombatSound::Magician},
		{TEXT("RareMagicianTower_C"), ECombatSound::Magician},
		{TEXT("EpicMagicianTower_C"), ECombatSound::Magician},
		{TEXT("NormalCastle_C"), ECombatSound::Castle},
		{TEXT("RareCastle_C"), ECombatSound::Castle},
		{TEXT("EpicCastle_C"), ECombatSound::Castle},
		{TEXT("FireTower_C"), ECombatSound::Fire},
		{TEXT("IceTower_C"), ECombatSound::Ice},
		{TEXT("ElecTower_C"), ECombatSound::Lightning},
		{TEXT("WindTower_C"), ECombatSound::Wind}
	};
	if (const ECombatSound* Sound = TowerSounds.Find(TowerClass))
	{
		PlayCombatSound(*Sound);
		return;
	}

	switch (Style)
	{
	case ETowerAttackStyle::Crossbow: PlayCombatSound(ECombatSound::Archer); break;
	case ETowerAttackStyle::Magic: PlayCombatSound(ECombatSound::Magician); break;
	case ETowerAttackStyle::Sand:
	case ETowerAttackStyle::Generic: PlayCombatSound(ECombatSound::Castle); break;
	}
}

void UT10TowerFeedbackSubsystem::PlayCombatSound(ECombatSound Sound)
{
	UWorld* World = GetWorld();
	if (!World || !World->AllowAudioPlayback())
	{
		return;
	}

	const bool bHit = Sound == ECombatSound::Hit;
	const double Now = World->GetRealTimeSeconds();
	if (const double* Previous = LastCombatSoundTime.Find(Sound);
		Previous && Now - *Previous < (bHit ? 0.035 : 0.055))
	{
		return;
	}
	LastCombatSoundTime.Add(Sound, Now);

	const FName ToneKey(*FString::Printf(TEXT("Combat_%d"), static_cast<int32>(Sound)));
	const TArray<int16>* Pcm = ToneCache.Find(ToneKey);
	if (!Pcm)
	{
		TArray<FTone> Tones;
		switch (Sound)
		{
		case ECombatSound::Hit:
			Tones = {{0.0f, 1850.0f, 0.024f, 0.37f, 850.0f}, {0.0f, 0.0f, 0.018f, 0.22f, 0.0f, true}};
			break;
		case ECombatSound::Archer:
			Tones = {{0.0f, 680.0f, 0.048f, 0.38f, 250.0f}, {0.011f, 0.0f, 0.075f, 0.36f, 0.0f, true}};
			break;
		case ECombatSound::Magician:
			Tones = {{0.0f, 490.0f, 0.13f, 0.46f, 900.0f}, {0.030f, 1318.5f, 0.10f, 0.23f}};
			break;
		case ECombatSound::Castle:
			Tones = {{0.0f, 145.0f, 0.13f, 0.59f, 58.0f}, {0.012f, 0.0f, 0.065f, 0.28f, 0.0f, true}};
			break;
		case ECombatSound::Fire:
			Tones = {{0.0f, 0.0f, 0.16f, 0.36f, 0.0f, true}, {0.0f, 360.0f, 0.17f, 0.44f, 95.0f},
				{0.050f, 0.0f, 0.05f, 0.20f, 0.0f, true}};
			break;
		case ECombatSound::Ice:
			Tones = {{0.0f, 1046.5f, 0.14f, 0.40f}, {0.021f, 1568.0f, 0.14f, 0.34f},
				{0.044f, 2093.0f, 0.12f, 0.16f}};
			break;
		case ECombatSound::Lightning:
			Tones = {{0.0f, 2200.0f, 0.042f, 0.39f, 260.0f}, {0.024f, 160.0f, 0.10f, 0.49f, 73.0f},
				{0.049f, 0.0f, 0.032f, 0.28f, 0.0f, true}};
			break;
		case ECombatSound::Wind:
			Tones = {{0.0f, 380.0f, 0.17f, 0.26f, 940.0f}, {0.020f, 0.0f, 0.16f, 0.39f, 0.0f, true},
				{0.056f, 1140.0f, 0.096f, 0.18f, 490.0f}};
			break;
		}
		Pcm = &ToneCache.Add(ToneKey, RenderTones(Tones));
	}
	PlayPcm(*Pcm, bHit ? 0.26f : 0.45f);
}

void UT10TowerFeedbackSubsystem::PlayPcm(const TArray<int16>& Pcm, float Volume)
{
	UWorld* World = GetWorld();
	if (!World || Pcm.IsEmpty())
	{
		return;
	}
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
	Wave->SetSampleRate(SampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = static_cast<float>(Pcm.Num()) / SampleRate;
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;
	Wave->QueueAudio(reinterpret_cast<const uint8*>(Pcm.GetData()), Pcm.Num() * sizeof(int16));

	UAudioComponent* AudioComponent = UGameplayStatics::SpawnSound2D(World, Wave, Volume);
	if (!AudioComponent)
	{
		return;
	}

	// 직접 만든 소리는 끝을 알 수 없으므로 길이만큼 재생 후 정지
	FTimerHandle StopHandle;
	World->GetTimerManager().SetTimer(StopHandle, FTimerDelegate::CreateWeakLambda(AudioComponent, [AudioComponent]()
	{
		AudioComponent->Stop();
	}), Wave->Duration + 0.1f, false);
}

FText UT10TowerFeedbackSubsystem::MakeLogMessage(ET10TowerFeedbackEvent Event, const ATowerBase* Tower, int32 Star, int32 OldStar) const
{
	const FString Stars = MakeStars(Star);
	const FString StarName = GetStarName(Star).ToString();
	FString TowerName = GetTowerName(Tower).ToString();
	if (TowerName.IsEmpty())
	{
		TowerName = FString::Printf(TEXT("%s 타워"), *StarName);
	}

	FString Message;
	switch (Event)
	{
	case ET10TowerFeedbackEvent::Summon:
		Message = Star >= HighestStar
			? FString::Printf(TEXT("%s %s 타워 소환!!"), *Stars, *StarName)
			: FString::Printf(TEXT("%s %s 타워 소환!"), *Stars, *StarName);
		break;

	case ET10TowerFeedbackEvent::Place:
		Message = FString::Printf(TEXT("%s %s 배치 완료"), *Stars, *TowerName);
		break;

	case ET10TowerFeedbackEvent::Resummon:
		if (OldStar < Star)
		{
			Message = FString::Printf(TEXT("재소환 성공! %s → %s %s"), *MakeStars(OldStar), *Stars, *TowerName);
		}
		else if (OldStar > Star)
		{
			Message = FString::Printf(TEXT("재소환 하락… %s → %s %s"), *MakeStars(OldStar), *Stars, *TowerName);
		}
		else
		{
			Message = FString::Printf(TEXT("재소환: %s %s"), *Stars, *TowerName);
		}
		break;

	case ET10TowerFeedbackEvent::Downgrade:
		Message = FString::Printf(TEXT("재소환 하락… %s → %s %s"), *MakeStars(OldStar), *Stars, *TowerName);
		break;

	case ET10TowerFeedbackEvent::Keep:
		Message = FString::Printf(TEXT("재소환: 등급 유지 %s %s"), *Stars, *TowerName);
		break;

	case ET10TowerFeedbackEvent::Move:
		Message = FString::Printf(TEXT("%s 이동"), *TowerName);
		break;
	}
	return FText::FromString(Message);
}

UObject* UT10TowerFeedbackSubsystem::LoadOptionalAsset(const FString& ObjectPath)
{
	if (const TWeakObjectPtr<UObject>* Cached = AssetCache.Find(ObjectPath))
	{
		if (Cached->IsValid())
		{
			return Cached->Get();
		}
	}
	if (MissingAssets.Contains(ObjectPath))
	{
		return nullptr;
	}

	// 없는 에셋을 매번 찾지 않도록 확인 후 기록
	const FString PackageName = FPackageName::ObjectPathToPackageName(ObjectPath);
	UObject* Asset = FPackageName::DoesPackageExist(PackageName)
		? StaticLoadObject(UObject::StaticClass(), nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet)
		: nullptr;

	if (Asset)
	{
		UE_LOG(LogTemp, Log, TEXT("타워 연출: %s 사용"), *ObjectPath);
		AssetCache.Add(ObjectPath, Asset);
	}
	else
	{
		MissingAssets.Add(ObjectPath);
	}
	return Asset;
}

UT10TowerLogWidget* UT10TowerFeedbackSubsystem::GetLogWidget()
{
	if (LogWidget)
	{
		return LogWidget;
	}

	APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
	if (!PlayerController || !PlayerController->IsLocalController())
	{
		return nullptr;
	}

	UClass* WidgetClass = Cast<UClass>(LoadOptionalAsset(T10TowerFeedback::LogWidgetClassPath));
	if (!WidgetClass || !WidgetClass->IsChildOf(UT10TowerLogWidget::StaticClass()))
	{
		WidgetClass = UT10TowerLogWidget::StaticClass();
	}

	LogWidget = CreateWidget<UT10TowerLogWidget>(PlayerController, WidgetClass);
	if (LogWidget)
	{
		// 클릭은 아래 게임 화면으로 통과
		LogWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		LogWidget->AddToViewport(5);
	}
	return LogWidget;
}
