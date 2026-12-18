// Те, що заклинання Наомі лишають у світі: снаряд і зона. Логіка на сервері

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "igruliaNaomi.h"
#include "igruliaSpell.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;

/** Вогняна куля або крижаний шип */
UCLASS()
class AigruliaSpellBolt : public AActor
{
	GENERATED_BODY()

public:
	AigruliaSpellBolt();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static void Launch(APawn* Caster, const FVector& From, const FVector& Direction, const FigruliaSpell& Spell, float Damage);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(Replicated)
	FLinearColor Color = FLinearColor::White;

	/** Шип вузький і довгий, куля кругла */
	UPROPERTY(Replicated)
	bool bSpike = false;

	FigruliaSpell Spell;
	float Damage = 0.f;
	bool bDone = false;

	void Burst(AActor* Direct);

	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnStopped(const FHitResult& Hit);
};

/** Вогняний стовп (вибух після телеграфу) або крижаний шторм (зона). Існує тільки на сервері, клієнти бачать AigruliaFx */
UCLASS()
class AigruliaSpellZone : public AActor
{
	GENERATED_BODY()

public:
	AigruliaSpellZone();

	static void Launch(APawn* Caster, const FVector& Location, const FigruliaSpell& Spell, float Damage);

	virtual void Tick(float DeltaSeconds) override;

protected:
	FigruliaSpell Spell;
	float Damage = 0.f;
	float Age = 0.f;
	float NextTick = 0.5f;

	/** Скільки секунд кожна ціль провела в штормі: довго стоїш, замерзнеш */
	TMap<TWeakObjectPtr<AActor>, float> Exposure;
};
