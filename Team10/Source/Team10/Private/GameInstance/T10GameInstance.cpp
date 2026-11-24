#include "GameInstance/T10GameInstance.h"
#include "AudioDevice.h"
#include "AudioDeviceManager.h"
#include "Sound/AudioSettings.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "Misc/ConfigCacheIni.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "GameInstance/T10StageProgressSave.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Feedback/T10TowerFeedbackSubsystem.h"
#include "GameMode/T10GameModeBase.h"
#include "Kismet/GameplayStatics.h"
#include "MoviePlayer.h"
#include "Misc/App.h"
#include "PipelineStateCache.h"
#include "ShaderCompiler.h"
#include "ShaderPipelineCache.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"
#include "../../TowerSummoner.h"

namespace
{
	constexpr TCHAR StageProgressSlot[] = TEXT("T10StageProgress");
	constexpr float FadeDuration = 0.4f;
	constexpr float LoadingArtworkFadeDuration = 0.55f;
	constexpr float StageEntryMusicFadeDuration = FadeDuration + LoadingArtworkFadeDuration;
	constexpr int32 TransitionZOrder = 10000;
	constexpr int32 RequiredShaderIdleFrames = 2;

	FName GetProgressStageId(FName StageId)
	{
		static const FName DirectEntryStageOne(TEXT("Stage01"));
		static const FName MenuStageOne(TEXT("Stage1"));
		return StageId == DirectEntryStageOne ? MenuStageOne : StageId;
	}

	bool HasPendingShaderWork()
	{
		return (GShaderCompilingManager && GShaderCompilingManager->IsCompiling()) ||
			FShaderPipelineCache::NumPrecompilesRemaining() > 0 ||
			PipelineStateCache::GetNumActivePipelinePrecompileTasks() > 0 ||
			PipelineStateCache::NumActivePrecacheRequests() > 0;
	}
}

bool UT10GameInstance::IsStageEntryPending() const
{
	return ScreenTransition == EScreenTransition::Travel || LoadedStageWorld.IsValid();
}

UT10GameInstance::UT10GameInstance()
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> Artwork(TEXT("/Game/Team10/UI/T_LoadingWizard.T_LoadingWizard"));
	LoadingArtworkTexture = Artwork.Object;
	static ConstructorHelpers::FObjectFinder<USoundWave> Menu(
		TEXT("/Game/Team10/Audio/BGM_LevelUp.BGM_LevelUp"));
	MenuTrack = Menu.Object;
}

void UT10GameInstance::Init()
{
	Super::Init();
	MusicClass = NewObject<USoundClass>(this);
	MusicClass->Properties.bIsMusic = true;
	VolumeMix = NewObject<USoundMix>(this);
	if (GConfig)
	{
		float PreviousVolume = 1.0f;
		GConfig->GetFloat(TEXT("T10.Audio"), TEXT("MasterVolume"), PreviousVolume, GGameUserSettingsIni);
		MusicVolume = EffectsVolume = PreviousVolume;
		GConfig->GetFloat(TEXT("T10.Audio"), TEXT("MusicVolume"), MusicVolume, GGameUserSettingsIni);
		GConfig->GetFloat(TEXT("T10.Audio"), TEXT("EffectsVolume"), EffectsVolume, GGameUserSettingsIni);
		MusicVolume = FMath::Clamp(MusicVolume, 0.0f, 1.0f);
		EffectsVolume = FMath::Clamp(EffectsVolume, 0.0f, 1.0f);
	}
	if (UGameplayStatics::DoesSaveGameExist(StageProgressSlot, 0))
	{
		StageProgress = Cast<UT10StageProgressSave>(UGameplayStatics::LoadGameFromSlot(StageProgressSlot, 0));
	}
	if (!StageProgress)
	{
		StageProgress = NewObject<UT10StageProgressSave>(this);
	}
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UT10GameInstance::HandleMapLoaded);
	if (GEngine)
	{
		GEngine->OnTravelFailure().AddUObject(this, &UT10GameInstance::HandleTravelFailure);
	}
	if (LoadingArtworkTexture)
	{
		LoadingArtworkBrush = MakeShared<FSlateBrush>();
		LoadingArtworkBrush->SetResourceObject(LoadingArtworkTexture);
		LoadingArtworkBrush->SetImageSize(FVector2D(LoadingArtworkTexture->GetSizeX(), LoadingArtworkTexture->GetSizeY()));
	}
}

void UT10GameInstance::Shutdown()
{
	if (GConfig)
	{
		GConfig->SetFloat(TEXT("T10.Audio"), TEXT("MusicVolume"), MusicVolume, GGameUserSettingsIni);
		GConfig->SetFloat(TEXT("T10.Audio"), TEXT("EffectsVolume"), EffectsVolume, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	StopMenuMusic();
	if (FAudioDeviceManager* Manager = FAudioDevice::GetAudioDeviceManager())
	{
		for (uint32 DeviceId : MixedAudioDevices)
		{
			if (FAudioDeviceHandle Device = Manager->GetAudioDevice(DeviceId); Device.IsValid())
			{
				Device->PopSoundMixModifier(VolumeMix);
				Device->UnregisterSoundClass(MusicClass);
			}
		}
	}
	MixedAudioDevices.Reset();
	FTSTicker::RemoveTicker(TransitionTicker);
	TransitionTicker.Reset();
	if (AActor* Actor = ShaderWarmupActor.Get())
	{
		Actor->Destroy();
	}
	ShaderWarmupActor.Reset();
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
	if (GEngine)
	{
		GEngine->OnTravelFailure().RemoveAll(this);
	}
	RemoveTransitionOverlay();
	Super::Shutdown();
}

void UT10GameInstance::SetMusicVolume(float Value)
{
	MusicVolume = FMath::Clamp(Value, 0.0f, 1.0f);
	if (UWorld* World = GetWorld())
	{
		ApplyAudioVolumes(*World);
	}
}

void UT10GameInstance::SetEffectsVolume(float Value)
{
	EffectsVolume = FMath::Clamp(Value, 0.0f, 1.0f);
	if (UWorld* World = GetWorld())
	{
		ApplyAudioVolumes(*World);
	}
}

void UT10GameInstance::ApplyAudioVolumes(UWorld& World)
{
	FAudioDeviceHandle Device = World.GetAudioDevice();
	if (!Device.IsValid() || !VolumeMix || !MusicClass)
	{
		return;
	}

	bool bAlreadyRegistered = false;
	MixedAudioDevices.Add(Device.GetDeviceID(), &bAlreadyRegistered);
	if (!bAlreadyRegistered)
	{
		Device->RegisterSoundClass(MusicClass);
		Device->PushSoundMixModifier(VolumeMix);
	}

	// Music is assigned its own class; existing gameplay sounds use Unreal's default class.
	Device->SetSoundMixClassOverride(VolumeMix, MusicClass, MusicVolume, 1.0f, 0.05f, false);
	Device->SetSoundMixClassOverride(VolumeMix, GetDefault<UAudioSettings>()->GetDefaultSoundClass(),
		EffectsVolume, 1.0f, 0.05f, true);
}

void UT10GameInstance::ConfigureMusic(UAudioComponent& Component, USoundWave& Track)
{
	Component.SoundClassOverride = MusicClass;
	Track.VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
	if (UWorld* World = Component.GetWorld())
	{
		ApplyAudioVolumes(*World);
	}
}

void UT10GameInstance::StopMenuMusic(float FadeSeconds)
{
	if (IsValid(MenuMusic))
	{
		if (FadeSeconds > 0.0f)
		{
			MenuMusic->FadeOut(FadeSeconds, 0.0f);
		}
		else
		{
			MenuMusic->Stop();
		}
	}
	MenuMusic = nullptr;
}

void UT10GameInstance::PlayMenuMusic()
{
	USoundWave* Track = MenuTrack;
	if (!Track || (IsValid(MenuMusic) && MenuMusic->Sound == Track && MenuMusic->IsPlaying()))
	{
		return;
	}

	UAudioComponent* Next = UGameplayStatics::CreateSound2D(this, Track);
	if (!Next)
	{
		return;
	}
	StopMenuMusic(0.65f);
	Track->bLooping = true;
	MenuMusic = Next;
	MenuMusic->bIsUISound = true;
	ConfigureMusic(*MenuMusic, *Track);
	MenuMusic->FadeIn(0.65f, 0.40f);
	UE_LOG(LogTemp, Log, TEXT("Menu music: %s"), *GetNameSafe(Track));
}

void UT10GameInstance::RevealMenu()
{
	PlayMenuMusic();
	if (ScreenTransition == EScreenTransition::Idle && AddTransitionOverlay(1.0f))
	{
		SetTransitionPhase(EScreenTransition::FadeFromBlack);
	}
}

void UT10GameInstance::FadeBetweenMenus(TFunction<void()> SwapMenu)
{
	if (ScreenTransition != EScreenTransition::Idle)
	{
		return;
	}
	if (!AddTransitionOverlay(0.0f))
	{
		SwapMenu();
		return;
	}

	PendingMenuSwap = MoveTemp(SwapMenu);
	SetTransitionPhase(EScreenTransition::FadeToBlack);
}

TSharedRef<SWidget> UT10GameInstance::MakeTransitionOverlay(TSharedPtr<SWidget>& OutArtwork) const
{
	const TSharedRef<SOverlay> Overlay = SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SImage).Image(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"))).ColorAndOpacity(FLinearColor::Black)
		];
	if (LoadingArtworkBrush)
	{
		const TSharedPtr<FSlateBrush> Brush = LoadingArtworkBrush;
		OutArtwork = SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
		[
			SNew(SImage).Image_Lambda([Brush]() { return Brush.Get(); })
		];
		Overlay->AddSlot()[OutArtwork.ToSharedRef()];
	}
	return Overlay;
}

bool UT10GameInstance::AddTransitionOverlay(float Opacity)
{
	UGameViewportClient* Viewport = GetGameViewportClient();
	if (!Viewport || !Viewport->GetGameViewportWidget().IsValid())
	{
		return false;
	}

	TransitionOverlay = MakeTransitionOverlay(TransitionArtwork);
	TransitionOverlay->SetRenderOpacity(Opacity);
	if (TransitionArtwork)
	{
		TransitionArtwork->SetVisibility(EVisibility::Collapsed);
	}
	Viewport->AddViewportWidgetContent(TransitionOverlay.ToSharedRef(), TransitionZOrder);
	TransitionViewport = Viewport;
	return true;
}

void UT10GameInstance::RemoveTransitionOverlay()
{
	if (UGameViewportClient* Viewport = TransitionViewport.Get(); Viewport && TransitionOverlay)
	{
		Viewport->RemoveViewportWidgetContent(TransitionOverlay.ToSharedRef());
	}
	TransitionViewport.Reset();
	TransitionOverlay.Reset();
	TransitionArtwork.Reset();
}

void UT10GameInstance::SetTransitionPhase(EScreenTransition Phase)
{
	ScreenTransition = Phase;
	TransitionElapsed = 0.0f;
	if (!TransitionTicker.IsValid())
	{
		TransitionTicker = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateUObject(this, &UT10GameInstance::TickTransition));
	}
}

bool UT10GameInstance::TickTransition(float DeltaSeconds)
{
	TransitionElapsed += FMath::Min(DeltaSeconds, 0.05f);
	const float Progress = FMath::Clamp(TransitionElapsed / FadeDuration, 0.0f, 1.0f);
	switch (ScreenTransition)
	{
	case EScreenTransition::FadeToBlack:
		TransitionOverlay->SetRenderOpacity(FMath::SmoothStep(0.0f, 1.0f, Progress));
		if (Progress >= 1.0f)
		{
			if (PendingMenuSwap)
			{
				TFunction<void()> SwapMenu = MoveTemp(PendingMenuSwap);
				SwapMenu();
				SetTransitionPhase(EScreenTransition::FadeFromBlack);
			}
			else
			{
				if (TransitionArtwork)
				{
					TransitionArtwork->SetRenderOpacity(0.0f);
					TransitionArtwork->SetVisibility(EVisibility::Visible);
				}
				SetTransitionPhase(EScreenTransition::ShowLoading);
			}
		}
		break;
	case EScreenTransition::ShowLoading:
		if (TransitionArtwork)
		{
			TransitionArtwork->SetRenderOpacity(FMath::SmoothStep(0.0f, LoadingArtworkFadeDuration, TransitionElapsed));
		}
		if (TransitionElapsed >= LoadingArtworkFadeDuration)
		{
			SetTransitionPhase(EScreenTransition::Travel);
			if (IsMoviePlayerEnabled())
			{
				TSharedPtr<SWidget> MovieArtwork;
				FLoadingScreenAttributes Attributes;
				Attributes.WidgetLoadingScreen = MakeTransitionOverlay(MovieArtwork);
				GetMoviePlayer()->SetupLoadingScreen(Attributes);
			}
			UGameplayStatics::OpenLevel(this, PendingLevel);
		}
		break;
	case EScreenTransition::WarmUpShaders:
		if (!bStageVisualsQueued)
		{
			bStageVisualsQueued = true;
			if (UWorld* World = LoadedStageWorld.Get())
			{
				PrecacheStageTowerVisuals(*World);
			}
			break;
		}
		// Keep ticking the engine so shader results and newly queued pipelines can be processed.
		ShaderIdleFrames = HasPendingShaderWork() ? 0 : ShaderIdleFrames + 1;
		if (ShaderIdleFrames >= RequiredShaderIdleFrames)
		{
			if (AActor* Actor = ShaderWarmupActor.Get())
			{
				Actor->Destroy();
			}
			ShaderWarmupActor.Reset();
			UE_LOG(LogTemp, Log, TEXT("Stage shader warmup complete: %s"), *GetNameSafe(LoadedStageWorld.Get()));
			SetTransitionPhase(EScreenTransition::FadeFromBlack);
		}
		break;
	case EScreenTransition::FadeFromBlack:
		if (TransitionOverlay)
		{
			TransitionOverlay->SetRenderOpacity(1.0f - FMath::SmoothStep(0.0f, 1.0f, Progress));
		}
		if (!TransitionOverlay || Progress >= 1.0f)
		{
			UWorld* StageWorld = LoadedStageWorld.Get();
			LoadedStageWorld.Reset();
			RemoveTransitionOverlay();
			ScreenTransition = EScreenTransition::Idle;
			TransitionTicker.Reset();
			if (StageWorld && StageWorld == GetWorld())
			{
				if (AT10GameModeBase* Mode = StageWorld->GetAuthGameMode<AT10GameModeBase>())
				{
					Mode->StartStagePhase();
				}
			}
			return false;
		}
		break;
	default:
		break;
	}
	return true;
}

void UT10GameInstance::HandleMapLoaded(UWorld* LoadedWorld)
{
	if (LoadedWorld && LoadedWorld->GetGameInstance() == this)
	{
		ApplyAudioVolumes(*LoadedWorld);
	}
	if (ScreenTransition != EScreenTransition::Travel || !LoadedWorld || LoadedWorld->GetGameInstance() != this)
	{
		return;
	}
	PendingLevel = NAME_None;
	LoadedStageWorld = LoadedWorld;
	RemoveTransitionOverlay();
	AddTransitionOverlay(1.0f);
	if (TransitionArtwork)
	{
		TransitionArtwork->SetVisibility(EVisibility::Visible);
	}
	ShaderIdleFrames = 0;
	bStageVisualsQueued = false;
	UE_LOG(LogTemp, Log, TEXT("Waiting for stage shader warmup: %s"), *GetNameSafe(LoadedWorld));
	SetTransitionPhase(EScreenTransition::WarmUpShaders);
}

void UT10GameInstance::PrecacheStageTowerVisuals(UWorld& World)
{
	TActorIterator<ATowerSummoner> Summoner(&World);
	if (!FApp::CanEverRender() || !Summoner)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.ObjectFlags = RF_Transient;
	AActor* Host = World.SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (!Host)
	{
		return;
	}
	Host->SetActorHiddenInGame(true);
	ShaderWarmupActor = Host;

	TSet<UClass*> PreparedClasses;
	for (; Summoner; ++Summoner)
	{
		Summoner->PrecacheLegendaryVisuals(*Host, PreparedClasses);
	}
	if (UT10TowerFeedbackSubsystem* Feedback = World.GetSubsystem<UT10TowerFeedbackSubsystem>())
	{
		Feedback->PrecacheLegendaryEffects(*Host);
	}
	UE_LOG(LogTemp, Log, TEXT("Queued legendary tower visuals during loading: %d classes"), PreparedClasses.Num());
}

void UT10GameInstance::HandleTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Error)
{
	if (World && World->GetGameInstance() == this && ScreenTransition == EScreenTransition::Travel)
	{
		PendingLevel = NAME_None;
		if (World->GetMapName().EndsWith(MainMenuLevelName.ToString()))
		{
			PlayMenuMusic();
		}
		SetTransitionPhase(EScreenTransition::FadeFromBlack);
	}
}

void UT10GameInstance::StartStage(FName StageId, FName LevelName)
{
	if (StageId.IsNone() || LevelName.IsNone())
	{
		UE_LOG(LogTemp, Warning, TEXT("UT10GameInstance::StartStage: StageId or LevelName is empty"));
		return;
	}
	if (ScreenTransition != EScreenTransition::Idle)
	{
		return;
	}

	SelectedStageId = StageId;
	SelectedLevelName = LevelName;
	if (AddTransitionOverlay(0.0f))
	{
		StopMenuMusic(StageEntryMusicFadeDuration);
		if (AT10GameModeBase* Mode = GetWorld()->GetAuthGameMode<AT10GameModeBase>())
		{
			Mode->FadeOutMusicForTravel(StageEntryMusicFadeDuration);
		}
		PendingLevel = LevelName;
		SetTransitionPhase(EScreenTransition::FadeToBlack);
	}
	else
	{
		StopMenuMusic();
		SetTransitionPhase(EScreenTransition::Travel);
		UGameplayStatics::OpenLevel(this, LevelName);
	}
}

void UT10GameInstance::RestartStage()
{
	StartStage(SelectedStageId, SelectedLevelName);
}

void UT10GameInstance::ReturnToMainMenu()
{
	if (MainMenuLevelName.IsNone())
	{
		UE_LOG(LogTemp, Warning, TEXT("ReturnToMainMenu: MainMenuLevelName 미지정"));
		return;
	}

	if (ScreenTransition != EScreenTransition::Idle)
	{
		return;
	}

	if (AT10GameModeBase* Mode = GetWorld()->GetAuthGameMode<AT10GameModeBase>())
	{
		Mode->FadeOutMusicForTravel(FadeDuration);
	}
	FadeBetweenMenus([this]()
	{
		UGameplayStatics::OpenLevel(this, MainMenuLevelName);
	});
}

void UT10GameInstance::MarkStageCleared(FName StageId)
{
	RecordStageResult(StageId, 0);
}

int32 UT10GameInstance::CalculateStageStars(int32 BaseHP)
{
	return (BaseHP >= 25) + (BaseHP >= 50) + (BaseHP >= 100);
}

int32 UT10GameInstance::GetStageStars(FName StageId) const
{
	const int32* Stars = StageProgress ? StageProgress->BestStars.Find(GetProgressStageId(StageId)) : nullptr;
	return Stars ? *Stars : INDEX_NONE;
}

void UT10GameInstance::RecordStageResult(FName StageId, int32 Stars)
{
	if (!StageProgress || StageId.IsNone() || Stars <= GetStageStars(StageId))
	{
		return;
	}

	StageProgress->BestStars.Add(GetProgressStageId(StageId), FMath::Clamp(Stars, 0, 3));
	if (!UGameplayStatics::SaveGameToSlot(StageProgress, StageProgressSlot, 0))
	{
		UE_LOG(LogTemp, Warning, TEXT("Could not save stage progress"));
	}
}
