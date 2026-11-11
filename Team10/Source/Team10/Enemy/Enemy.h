// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Enemy.generated.h"


class AEnemyPath;
class UCapsuleComponent;
class UPaperFlipbookComponent;

UCLASS()
class TEAM10_API AEnemy : public APawn
{
	GENERATED_BODY()

public:
	AEnemy();

	void SetPath(AEnemyPath* InPath);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy|Health",
		meta = (ClampMin = "1.0"))
	float MaxHp = 100.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Enemy|Health")
	float CurrentHp = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UCapsuleComponent> Capsule;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UPaperFlipbookComponent> Sprite;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Movement")
	TObjectPtr<AEnemyPath> Path;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement", meta = (ClampMin = "0.0"))
	float MoveSpeed = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	FRotator SpriteRotationOffset = FRotator::ZeroRotator;

private:
	float DistanceAlongPath = 0.0f;

	void UpdatePathTransform();

public:	

	virtual float TakeDamage(
		float DamageAmount,
		const FDamageEvent& DamageEvent,
		AController* EventInstigator,
		AActor* DamageCauser
	) override;
	// Called every frame
	virtual void Tick(float DeltaTime) override;


};
