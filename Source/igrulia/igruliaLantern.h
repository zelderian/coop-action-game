// Лампада ордену: предмет для цілі «донести». Хто несе, той не б'ється. У її світлі розбиті лати не збираються, а тіні не зникають

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "igruliaLantern.generated.h"

class AigruliaCharacter;
class UPointLightComponent;
class UStaticMeshComponent;

UCLASS()
class AigruliaLantern : public AActor
{
	GENERATED_BODY()

public:
	AigruliaLantern();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	static AigruliaLantern* Find(const UWorld* World);

	/** Чи дістає світло до цієї точки (стіни його зупиняють) */
	static bool IsLit(const UWorld* World, const FVector& Location);

	AigruliaCharacter* GetCarrier() const { return Carrier; }
	bool IsInReach(const AigruliaCharacter* Hero) const;

	// Сервер
	bool TryPickUp(AigruliaCharacter* Hero);
	void Drop();

	/** Відкинути на інше місце (з рук теж) */
	void MoveTo(const FVector& Place);

	/** Поставити на п'єдестал назавжди */
	void Deliver(const FVector& Place);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Flame;

	/** Коло на підлозі: межа, в якій світло працює */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Circle;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(Replicated)
	TObjectPtr<AigruliaCharacter> Carrier;

	UPROPERTY(Replicated)
	bool bDelivered = false;
};
