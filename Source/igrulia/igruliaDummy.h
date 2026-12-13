// Тренувальний манекен: HP, шкода, смерть, повернення до життя через кілька секунд

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AbilitySystemInterface.h"
#include "igruliaDummy.generated.h"

class UStaticMeshComponent;
class UAbilitySystemComponent;
class UigruliaAttributeSet;
struct FOnAttributeChangeData;

UCLASS()
class AigruliaDummy : public AActor, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AigruliaDummy();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UigruliaAttributeSet> AttributeSet;

	/** Через скільки секунд манекен оживає  */
	UPROPERTY(EditAnywhere, Category = "Dummy")
	float RespawnDelay = 3.f;

	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bDead = false;

	UFUNCTION()
	void OnRep_Dead();

	void OnHealthChanged(const FOnAttributeChangeData& Data);
	void Respawn();

	FTimerHandle RespawnTimer;
};
