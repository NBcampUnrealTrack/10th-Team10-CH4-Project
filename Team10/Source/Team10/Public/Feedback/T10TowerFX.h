#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Feedback/T10TowerFeedbackSubsystem.h"
#include "T10TowerFX.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UStaticMeshComponent;

// 에셋 없이 기본 도형과 빛으로 만든 타워 소환·배치 이펙트
// 등급이 높을수록 크고 길며, ★3부터 빛기둥, ★4는 별빛 조각이 추가된다
UCLASS(NotBlueprintable)
class TEAM10_API AT10TowerFX : public AActor
{
	GENERATED_BODY()

public:
	AT10TowerFX();
	virtual void Tick(float DeltaSeconds) override;

	void Setup(ET10TowerFeedbackEvent InEvent, int32 InStar, const FLinearColor& InColor);
	static UMaterialInterface* PrecacheGlow(AActor& Host);

private:
	UStaticMeshComponent* CreateShape(const TCHAR* Name, UStaticMesh* Mesh);
	void ApplyMaterial(UStaticMeshComponent* Shape, UMaterialInterface* Material);
	void SetShapeColor(UStaticMeshComponent* Shape, float Opacity);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> FlashLight;

	// 바닥에 퍼지는 원판
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Wave;

	// ★3 이상 빛기둥
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Pillar;

	// 위로 돌며 올라가는 조각
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Sparks;

	ET10TowerFeedbackEvent Event = ET10TowerFeedbackEvent::Place;
	int32 Star = 1;
	int32 ActiveSparkCount = 0;
	FLinearColor Color = FLinearColor::White;

	float Duration = 0.5f;
	float Elapsed = 0.0f;
	float WaveMaxScale = 2.0f;
	float PillarHeight = 0.0f;
	float LightPeak = 0.0f;
};
