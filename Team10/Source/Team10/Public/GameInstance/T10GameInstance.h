#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "T10GameInstance.generated.h"

class SWidget;
class UAudioComponent;
class USoundWave;
class UT10StageProgressSave;
class UGameViewportClient;
class UTexture2D;
struct FSlateBrush;

UCLASS()
class TEAM10_API UT10GameInstance : public UGameInstance
{
	GENERATED_BODY()
	
public:
	UT10GameInstance();
	virtual void Init() override;
	virtual void Shutdown() override;

	USoundWave* GetMenuTrack() const { return MenuTrack.Get(); }
	float GetMusicVolume() const { return MusicVolume; }
	float GetEffectsVolume() const { return EffectsVolume; }
	void SetMusicVolume(float Value);
	void SetEffectsVolume(float Value);
	void ConfigureMusic(UAudioComponent& Component, USoundWave& Track);
	void RevealMenu();
	void FadeBetweenMenus(TFunction<void()> SwapMenu);
	bool IsStageEntryPending() const;

	UFUNCTION(BlueprintCallable, Category = "T10|Stage")
	void StartStage(FName StageId, FName LevelName);

	UFUNCTION(BlueprintPure, Category = "T10|Stage")
	FName GetSelectedStageId() const { return SelectedStageId; }

	// 스테이지 재 시작
	UFUNCTION(BlueprintCallable, Category = "T10|Stage")
	void RestartStage();

	// 메뉴 레벨로 이동
	UFUNCTION(BlueprintCallable, Category = "T10|Stage")
	void ReturnToMainMenu();

	UFUNCTION(BlueprintCallable, Category = "T10|Stage")
	void MarkStageCleared(FName StageId);

	UFUNCTION(BlueprintCallable, Category = "T10|Stage")
	bool IsStageCleared(FName StageId) const { return GetStageStars(StageId) != INDEX_NONE; }

	void RecordStageResult(FName StageId, int32 Stars);
	int32 GetStageStars(FName StageId) const;
	static int32 CalculateStageStars(int32 BaseHP);

private:
	enum class EScreenTransition : uint8
	{
		Idle,
		FadeToBlack,
		ShowLoading,
		Travel,
		WarmUpShaders,
		FadeFromBlack
	};

	void ApplyAudioVolumes(UWorld& World);
	void PlayMenuMusic();
	void StopMenuMusic(float FadeSeconds = 0.0f);
	void SetTransitionPhase(EScreenTransition Phase);
	bool TickTransition(float DeltaSeconds);
	void PrecacheStageTowerVisuals(UWorld& World);
	bool AddTransitionOverlay(float Opacity);
	void RemoveTransitionOverlay();
	TSharedRef<SWidget> MakeTransitionOverlay(TSharedPtr<SWidget>& OutArtwork) const;
	void HandleMapLoaded(UWorld* LoadedWorld);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Error);

	UPROPERTY()
	TObjectPtr<UTexture2D> LoadingArtworkTexture;

	UPROPERTY()
	TObjectPtr<USoundWave> MenuTrack;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MenuMusic;

	TSharedPtr<FSlateBrush> LoadingArtworkBrush;
	TSharedPtr<SWidget> TransitionOverlay;
	TSharedPtr<SWidget> TransitionArtwork;
	TWeakObjectPtr<UGameViewportClient> TransitionViewport;
	TWeakObjectPtr<UWorld> LoadedStageWorld;
	TWeakObjectPtr<AActor> ShaderWarmupActor;
	TFunction<void()> PendingMenuSwap;
	FName PendingLevel = NAME_None;
	FTSTicker::FDelegateHandle TransitionTicker;
	EScreenTransition ScreenTransition = EScreenTransition::Idle;
	UPROPERTY(Transient)
	TObjectPtr<class USoundClass> MusicClass;

	UPROPERTY(Transient)
	TObjectPtr<class USoundMix> VolumeMix;

	TSet<uint32> MixedAudioDevices;
	float MusicVolume = 1.0f;
	float EffectsVolume = 1.0f;
	float TransitionElapsed = 0.0f;
	int32 ShaderIdleFrames = 0;
	bool bStageVisualsQueued = false;

	// 선택한 스테이지 ID (정보)
	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	FName SelectedStageId = NAME_None; 

	UPROPERTY(VisibleInstanceOnly, Category = "T10|Debug")
	FName SelectedLevelName = NAME_None;

	UPROPERTY(Transient)
	TObjectPtr<UT10StageProgressSave> StageProgress;

	UPROPERTY(EditDefaultsOnly, Category = "T10|Config")
	FName MainMenuLevelName = NAME_None;

	
};
