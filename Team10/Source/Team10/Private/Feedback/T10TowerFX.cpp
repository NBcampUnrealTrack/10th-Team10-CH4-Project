#include "Feedback/T10TowerFX.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 MaxSparkCount = 8;

	// 엔진 기본 도형은 지름 100 기준
	constexpr float ShapeSize = 100.0f;

	const FName ColorParameter(TEXT("Color"));
	const FName OpacityParameter(TEXT("Opacity"));

	UMaterialInterface* LoadGlowMaterial()
	{
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Engine/EngineDebugMaterials/M_SimpleUnlitTranslucent.M_SimpleUnlitTranslucent"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		return Material ? Material : LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	float FXEaseOut(float Alpha)
	{
		return 1.0f - FMath::Square(1.0f - Alpha);
	}
}

AT10TowerFX::AT10TowerFX()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	FlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlashLight"));
	FlashLight->SetupAttachment(SceneRoot);
	FlashLight->SetRelativeLocation(FVector(0.0f, 0.0f, 120.0f));
	FlashLight->SetCastShadows(false);
	FlashLight->SetIntensity(0.0f);

	Wave = CreateShape(TEXT("Wave"), CylinderMesh.Object);
	Pillar = CreateShape(TEXT("Pillar"), CylinderMesh.Object);

	for (int32 Index = 0; Index < MaxSparkCount; ++Index)
	{
		Sparks.Add(CreateShape(*FString::Printf(TEXT("Spark%d"), Index), SphereMesh.Object));
	}
}

UStaticMeshComponent* AT10TowerFX::CreateShape(const TCHAR* Name, UStaticMesh* Mesh)
{
	UStaticMeshComponent* Shape = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Shape->SetupAttachment(SceneRoot);
	Shape->SetStaticMesh(Mesh);
	Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shape->SetGenerateOverlapEvents(false);
	Shape->SetCastShadow(false);
	Shape->SetVisibility(false);
	return Shape;
}

void AT10TowerFX::Setup(ET10TowerFeedbackEvent InEvent, int32 InStar, const FLinearColor& InColor)
{
	Event = InEvent;
	Star = FMath::Clamp(InStar, 1, 4);
	Color = InColor;

	const bool bSummon = Event == ET10TowerFeedbackEvent::Summon || Event == ET10TowerFeedbackEvent::Resummon;
	if (Event == ET10TowerFeedbackEvent::Downgrade)
	{
		// 하락: 검붉은 기운이 퍼지고 잿빛 조각이 떨어짐
		Duration = 1.1f;
		WaveMaxScale = 3.0f;
		PillarHeight = 0.0f;
		ActiveSparkCount = MaxSparkCount;
		LightPeak = 2500.0f;
		Color = FLinearColor(0.45f, 0.03f, 0.03f);
	}
	else if (Event == ET10TowerFeedbackEvent::Keep)
	{
		// 유지: 같은 등급 색 고리가 한 바퀴 돌고 사라짐
		Duration = 0.8f;
		WaveMaxScale = 2.2f;
		PillarHeight = 0.0f;
		ActiveSparkCount = 6;
		LightPeak = 1800.0f;
		Color = FMath::Lerp(FLinearColor(0.7f, 0.75f, 0.85f), Color, 0.5f);
	}
	else if (bSummon)
	{
		// 등급이 높을수록 크고 길게
		Duration = 0.6f + 0.3f * Star;
		WaveMaxScale = 1.5f + 0.8f * Star;
		PillarHeight = Star >= 4 ? 8.0f : (Star == 3 ? 4.0f : 0.0f);
		ActiveSparkCount = Star >= 4 ? MaxSparkCount : (Star == 3 ? 4 : 0);
		LightPeak = 3000.0f * Star;
	}
	else
	{
		// 배치: 바닥에 짧게 퍼지는 먼지 원
		Duration = 0.45f;
		WaveMaxScale = 2.4f;
		PillarHeight = 0.0f;
		ActiveSparkCount = 0;
		LightPeak = 1500.0f;
		Color = FMath::Lerp(FLinearColor(0.9f, 0.85f, 0.7f), Color, 0.4f);
	}

	// 반투명 무광 재질이 있으면 사용, 없으면 기본 도형 재질
	UMaterialInterface* Material = LoadGlowMaterial();

	ApplyMaterial(Wave, Material);
	Wave->SetVisibility(true);

	if (PillarHeight > 0.0f)
	{
		ApplyMaterial(Pillar, Material);
		Pillar->SetVisibility(true);
	}

	for (int32 Index = 0; Index < ActiveSparkCount; ++Index)
	{
		ApplyMaterial(Sparks[Index], Material);
		Sparks[Index]->SetVisibility(true);
	}

	FlashLight->SetLightColor(Color);
	FlashLight->SetAttenuationRadius(300.0f + 150.0f * Star);
	FlashLight->SetIntensity(LightPeak);

	Elapsed = 0.0f;
	Tick(0.0f);
}

void AT10TowerFX::ApplyMaterial(UStaticMeshComponent* Shape, UMaterialInterface* Material)
{
	if (Material)
	{
		Shape->SetMaterial(0, UMaterialInstanceDynamic::Create(Material, this));
	}
}

UMaterialInterface* AT10TowerFX::PrecacheGlow(AActor& Host)
{
	UMaterialInterface* Material = LoadGlowMaterial();
	const AT10TowerFX* Defaults = GetDefault<AT10TowerFX>();
	// Wave and pillar use the same cylinder and material. Sparks use a sphere.
	for (UStaticMeshComponent* Template : {Defaults->Wave.Get(), Defaults->Sparks[0].Get()})
	{
		UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(
			&Host, NAME_None, RF_Transient, Template);
		Component->SetupAttachment(nullptr);
		Component->SetVisibility(true);
		if (Material)
		{
			Component->SetMaterial(0, Material);
		}
		Host.AddInstanceComponent(Component);
		Component->RegisterComponent();
		Component->PrecachePSOs();
	}
	return Material;
}

void AT10TowerFX::SetShapeColor(UStaticMeshComponent* Shape, float Opacity)
{
	if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Shape->GetMaterial(0)))
	{
		// 밝게 빛나 보이도록 색을 키움
		FLinearColor GlowColor = Color * 3.0f;
		GlowColor.A = Opacity;
		Material->SetVectorParameterValue(ColorParameter, GlowColor);
		Material->SetScalarParameterValue(OpacityParameter, Opacity);
	}
}

void AT10TowerFX::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Elapsed += DeltaSeconds;
	const float Alpha = FMath::Clamp(Elapsed / Duration, 0.0f, 1.0f);
	const float Remain = 1.0f - Alpha;

	// 바닥 원판: 빠르게 퍼지며 옅어짐
	const float WaveScale = FMath::Lerp(0.2f, WaveMaxScale, FXEaseOut(Alpha));
	Wave->SetRelativeScale3D(FVector(WaveScale, WaveScale, 0.02f));
	Wave->SetRelativeLocation(FVector(0.0f, 0.0f, 3.0f));
	SetShapeColor(Wave, Remain * 0.6f);

	// 빛기둥: 앞부분에 솟아오르고 점점 가늘어짐
	if (PillarHeight > 0.0f)
	{
		const float Height = PillarHeight * FXEaseOut(FMath::Min(1.0f, Alpha * 4.0f));
		const float Width = FMath::Lerp(0.7f, 0.05f, Alpha);
		Pillar->SetRelativeScale3D(FVector(Width, Width, FMath::Max(Height, 0.01f)));
		Pillar->SetRelativeLocation(FVector(0.0f, 0.0f, Height * ShapeSize * 0.5f));
		SetShapeColor(Pillar, Remain * 0.45f);
	}

	const bool bDowngrade = Event == ET10TowerFeedbackEvent::Downgrade;

	// 조각: 타워 주위를 돌며 위로 (하락은 위에서 아래로 떨어짐)
	for (int32 Index = 0; Index < ActiveSparkCount; ++Index)
	{
		if (bDowngrade)
		{
			const float Angle = 2.0f * PI * Index / ActiveSparkCount;
			const float Radius = 40.0f + 50.0f * Alpha;
			const float Height = FMath::Max(5.0f, 260.0f * (1.0f - FMath::Square(Alpha)));
			Sparks[Index]->SetRelativeLocation(FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, Height));
			Sparks[Index]->SetRelativeScale3D(FVector(0.12f * Remain + 0.03f));
			SetShapeColor(Sparks[Index], Remain * 0.8f);
			continue;
		}

		if (Event == ET10TowerFeedbackEvent::Keep)
		{
			// 제자리 높이에서 한 바퀴 회전
			const float Angle = 2.0f * PI * (static_cast<float>(Index) / ActiveSparkCount + FXEaseOut(Alpha));
			Sparks[Index]->SetRelativeLocation(FVector(FMath::Cos(Angle) * 80.0f, FMath::Sin(Angle) * 80.0f, 100.0f));
			Sparks[Index]->SetRelativeScale3D(FVector(0.12f * Remain + 0.02f));
			SetShapeColor(Sparks[Index], Remain);
			continue;
		}

		const float Angle = 2.0f * PI * (static_cast<float>(Index) / ActiveSparkCount + Alpha * 1.5f);
		const float Radius = 60.0f + 90.0f * FXEaseOut(Alpha);
		const float Height = 30.0f + 320.0f * Alpha;
		Sparks[Index]->SetRelativeLocation(FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, Height));
		Sparks[Index]->SetRelativeScale3D(FVector(0.15f * Remain + 0.02f));
		SetShapeColor(Sparks[Index], Remain);
	}

	// 하락은 불안하게 깜빡이며 꺼짐
	const float Flicker = bDowngrade ? 0.5f + 0.5f * FMath::Abs(FMath::Sin(Elapsed * 30.0f)) : 1.0f;
	FlashLight->SetIntensity(LightPeak * FMath::Square(Remain) * Flicker);

	if (Alpha >= 1.0f)
	{
		Destroy();
	}
}
