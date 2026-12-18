// Стріла лучника: летить на сервері, шкодить гравцям, крізь своїх пролітає

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "igruliaArrow.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;

UCLASS()
class AigruliaArrow : public AActor
{
	GENERATED_BODY()

public:
	AigruliaArrow();

	/** Шкода. Стрілець береться з Instigator */
	float Damage = 12.f;

	static constexpr float Speed = 2400.f;

protected:
	virtual void BeginPlay() override;

	/** Чи лишається в стіні після влучання */
	bool bSticks = true;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProjectileMovementComponent> Movement;

	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnStopped(const FHitResult& Hit);
};

/** Темний снаряд праведника: повільний і помітний, від нього можна відійти */
UCLASS()
class AigruliaDarkOrb : public AigruliaArrow
{
	GENERATED_BODY()

public:
	AigruliaDarkOrb();

	static constexpr float OrbSpeed = 750.f;

protected:
	virtual void BeginPlay() override;
};
