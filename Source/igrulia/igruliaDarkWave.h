// Хвиля темряви Чорного лицаря. Вузька висока: відійти вбік. Широка низька: перестрибнути

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "igruliaDarkWave.generated.h"

class UBoxComponent;
class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;

UCLASS()
class AigruliaDarkWave : public AActor
{
	GENERATED_BODY()

public:
	AigruliaDarkWave();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static constexpr float Speed = 1100.f;

	/** Ширина хвилі (см): телеграф на підлозі показує ту саму смугу */
	static float GetWidth(bool bWideWave) { return bWideWave ? 520.f : 110.f; }

	/** Сервер. Напрямок = поворот Owner */
	static void Launch(APawn* Caster, float InDamage, float Range, bool bInWide);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> Root;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UBoxComponent> Blade;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(Replicated)
	bool bWide = false;

	float Damage = 30.f;
	TSet<TWeakObjectPtr<AActor>> Struck;

	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnStopped(const FHitResult& Hit);
};
