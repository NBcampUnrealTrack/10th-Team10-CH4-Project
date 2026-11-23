#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "T10TowerFeedbackSubsystem.generated.h"

class ATowerBase;
class UT10TowerLogWidget;
enum class ETowerAttackStyle : uint8;

UENUM(BlueprintType)
enum class ET10TowerFeedbackEvent : uint8
{
	Summon		UMETA(DisplayName = "Summon"),
	Place		UMETA(DisplayName = "Place"),
	Resummon	UMETA(DisplayName = "Resummon"),
	Move		UMETA(DisplayName = "Move"),
	// 재소환으로 등급이 떨어짐
	Downgrade	UMETA(DisplayName = "Downgrade"),
	// 재소환했지만 등급 유지
	Keep		UMETA(DisplayName = "Keep")
};

namespace T10TowerFeedback
{
	// 디자이너가 만든 에셋이 있으면 그것을 쓰고, 없으면 코드로 만든 기본 연출을 사용
	// 소환: BP_TowerSummonFX_1~4, SFX_TowerSummon_1~4 / 배치: BP_TowerPlaceFX, SFX_TowerPlace
	// 재소환 하락: BP_TowerDowngradeFX, SFX_TowerDowngrade / 재소환 유지: BP_TowerKeepFX, SFX_TowerKeep
	inline const TCHAR* EffectFolder = TEXT("/Game/Team10/FX");
	inline const TCHAR* SoundFolder = TEXT("/Game/Team10/Audio");
	// 반짝임을 띄울 HUD 위젯 이름 (앞에서부터 찾음: 타워 대기 칸, 소환 버튼)
	inline const TCHAR* SummonFlashTargets[] = { TEXT("Build_1"), TEXT("Build_Button") };

	inline const TCHAR* LogWidgetClassPath = TEXT("/Game/Team10/UI/WBP_TowerLog.WBP_TowerLog_C");

	constexpr float SoundVolume = 0.7f;

	// VFX 팩 이펙트 전체 크기 배율 (칸별 크기에 곱함)
	constexpr float ParticleScale = 2.0f;

	// 처음 배치할 때 등급 소환 이펙트를 함께 보여 줄 최소 등급 (★1은 배치 먼지만)
	constexpr int32 MinStarForPlaceSummonEffect = 2;

	// 이펙트 생성을 멈춘 뒤 남은 입자가 사라질 시간, 이후 강제 제거
	constexpr float ParticleFadeTime = 1.0f;

	// Absorption FX(흡수 에너지)만 추가로 키움
	constexpr float AbsorptionScale = 2.0f;

	// 배치·이동 '쿵' 소리만 더 크게 (SoundVolume에 곱함)
	constexpr float PlaceSoundBoost = 2.0f;

	// 재소환으로 사라진 타워와 새 타워를 같은 자리로 판단하는 거리와 시간
	constexpr float ReplaceMatchDistance = 50.0f;
	constexpr float ReplaceMatchTime = 0.5f;

	// 이 거리 이상 움직이면 타워 이동으로 판단
	constexpr float MoveThreshold = 5.0f;
}

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FT10OnTowerFeedback, ET10TowerFeedbackEvent, Event, ATowerBase*, Tower, int32, Star);

// 타워 소환, 배치, 재소환 순간에 등급별 이펙트와 효과음, 상단 로그를 보여 준다
// 타워 코드를 고치지 않도록 스폰과 배치 상태를 지켜보는 방식으로 동작
UCLASS()
class TEAM10_API UT10TowerFeedbackSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	void PrecacheLegendaryEffects(AActor& Host);
	void PlayEnemyHitSound();
	void PlayTowerAttackSound(ETowerAttackStyle Style, FName TowerClass);
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

public:
	// 재소환 결과가 등급 유지일 때 TowerSummoner가 호출 (새 타워가 생기지 않아 직접 알려 줘야 함)
	void NotifyResummonKept(ATowerBase* Tower);

	// 상단 로그에 한 줄 추가
	UFUNCTION(BlueprintCallable, Category = "T10|Feedback")
	void AddLog(const FText& Message, FLinearColor Color);

	// 등급 색 (★1 흰색, ★2 파랑, ★3 보라, ★4 금색)
	UFUNCTION(BlueprintPure, Category = "T10|Feedback")
	static FLinearColor GetStarColor(int32 Star);

	// 등급 이름 (일반, 희귀, 에픽, 전설)
	UFUNCTION(BlueprintPure, Category = "T10|Feedback")
	static FText GetStarName(int32 Star);

	UPROPERTY(BlueprintAssignable, Category = "T10|Event")
	FT10OnTowerFeedback OnTowerFeedback;

private:
	enum class ECombatSound : uint8;
	void PlayCombatSound(ECombatSound Sound);
	void PlayPcm(const TArray<int16>& Pcm, float Volume);
	TMap<ECombatSound, double> LastCombatSoundTime;

	struct FPlacedTower
	{
		int32 Star = 1;
		FVector Location = FVector::ZeroVector;
	};

	struct FRemovedTower
	{
		int32 Star = 1;
		FVector Location = FVector::ZeroVector;
		double Time = 0.0;
	};

	UFUNCTION()
	void HandleTowerDestroyed(AActor* DestroyedActor);

	void HandleActorSpawned(AActor* SpawnedActor);
	void CheckSpawnedTowers();
	void CheckPendingTowers();
	void CheckPlacedTowers();
	void TrackPlacedTower(ATowerBase* Tower, int32 Star);

	void PlayFeedback(ET10TowerFeedbackEvent Event, ATowerBase* Tower, int32 Star, int32 OldStar = 0);
	void SpawnEffect(ET10TowerFeedbackEvent Event, ATowerBase* Tower, int32 Star);
	void SpawnParticles(ET10TowerFeedbackEvent Event, ATowerBase* Tower, int32 Star);

	// 소환 순간 HUD의 대기 칸(없으면 소환 버튼) 위에 반짝임
	void ShowSummonFlash(int32 Star);
	void PlaySound(ET10TowerFeedbackEvent Event, int32 Star);
	FText MakeLogMessage(ET10TowerFeedbackEvent Event, const ATowerBase* Tower, int32 Star, int32 OldStar) const;

	int32 FindTowerStar(const ATowerBase* Tower) const;
	int32 FindReplacedStar(const FVector& Location);
	UObject* LoadOptionalAsset(const FString& ObjectPath);

	UPROPERTY(Transient)
	TSet<TObjectPtr<UObject>> PreloadedLegendaryAssets;
	UT10TowerLogWidget* GetLogWidget();

	// 이번 프레임에 생긴 타워 (등급과 배치 여부는 스폰 함수가 끝난 뒤에 확인)
	TArray<TWeakObjectPtr<ATowerBase>> SpawnedTowers;

	// 소환 후 배치를 기다리는 타워
	TArray<TWeakObjectPtr<ATowerBase>> PendingTowers;

	// 숨겨진 채 소환돼 아직 소환 이펙트를 못 보여 준 타워
	TSet<TWeakObjectPtr<ATowerBase>> UnrevealedTowers;

	TMap<TWeakObjectPtr<ATowerBase>, FPlacedTower> PlacedTowers;
	TArray<FRemovedTower> RemovedTowers;

	// 효과음 PCM 데이터 (한 번 만든 소리는 재사용)
	TMap<FName, TArray<int16>> ToneCache;

	TMap<FString, TWeakObjectPtr<UObject>> AssetCache;
	TSet<FString> MissingAssets;

	UPROPERTY()
	TObjectPtr<UT10TowerLogWidget> LogWidget;
	FDelegateHandle ActorSpawnedHandle;
};
