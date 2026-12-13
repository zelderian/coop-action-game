// Базова атака: перевірка влучання і шкода рахуються ТІЛЬКИ на сервері

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "igruliaGA_BasicAttack.generated.h"

UCLASS()
class UigruliaGA_BasicAttack : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UigruliaGA_BasicAttack();

	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

protected:
	/** Шкода за один удар */
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	float Damage = 20.f;

	/** Дальність удару (см від центру персонажа) */
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	float Range = 200.f;

	/** Радіус сфери удару (см) */
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	float Radius = 80.f;

	/** Тривалість удару, поки не можна бити знову (с) */
	UPROPERTY(EditDefaultsOnly, Category = "Attack")
	float Duration = 0.5f;

	UFUNCTION()
	void OnAttackFinished();

	void DoHitCheck();
};
