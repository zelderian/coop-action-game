// Коса Каэля. У руці, в польоті, застрягла в цілі або в землі (тоді вона міна), повертається через портал

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "igruliaScythe.generated.h"

class AigruliaCharacter;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UENUM()
enum class EigruliaScytheState : uint8
{
	InHand,
	Flying,
	Stuck
};

UCLASS()
class AigruliaScythe : public AActor
{
	GENERATED_BODY()

public:
	AigruliaScythe();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	bool IsInHand() const { return State == EigruliaScytheState::InHand; }
	bool IsFlying() const { return State == EigruliaScytheState::Flying; }
	AigruliaCharacter* GetWielder() const;
	AActor* GetStuckTarget() const { return State == EigruliaScytheState::Stuck ? StuckTarget.Get() : nullptr; }
	FVector GetFlightDirection() const { return Direction; }

	// ----- Сервер -----

	void Throw(const FVector& AimPoint);

	/** Портал відкривається там, де коса, і повертає її в руку. Звичайного ворога тягне за собою */
	void Recall();

	/** Без порталу й шкоди (нокаут, смерть, зміна героя) */
	void ReturnToHand();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	/** Тримає модель: на руці або крутиться в польоті */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Spinner;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Handle;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Blade;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> BladeTip;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	EigruliaScytheState State = EigruliaScytheState::InHand;

	UFUNCTION()
	void OnRep_State();

	void AttachToHand();
	void TickFlight(float DeltaSeconds);
	void StickTo(AActor* Target, const FVector& Location);

	/** Упасти на підлогу під собою */
	void DropToGround(bool bAsMine);

	FVector Direction = FVector::ForwardVector;
	float Travelled = 0.f;
	float StuckTime = 0.f;
	float AwayTime = 0.f;
	bool bMineReady = false;
	bool bInTarget = false;
	TWeakObjectPtr<AActor> StuckTarget;

	/** Насичена коса прошиває всіх на шляху, кожного один раз */
	TSet<TWeakObjectPtr<AActor>> Pierced;

	/** Лезо світиться від енергії господаря */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> BladeMaterials;
	void UpdateGlow();
};
