// Єдиний шлях шкоди в грі. Удари, стріли й заклинання викликають Hit, стани (горіння, кровотеча) викликають Apply.
// Множники типів, щит, блок і ухилення рахуються в UigruliaAttributeSet::PreGameplayEffectExecute

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "AbilitySystemComponent.h"
#include "igruliaStatus.h"
#include "igruliaTags.h"

namespace igruliaDamage
{
	/** Сервер: чиста шкода. Type: Damage.Physical, Element.*. bFromStatus = щит і блок її не зупиняють */
	void Apply(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Damage, const FGameplayTag& Type, bool bFromStatus = false);

	/**
	 * Сервер: влучання. Враховує команди, силу героя, афікси й відлуння нападника.
	 * Повертає true, якщо ціль справді втратила HP (щит, блок і ухилення дають false)
	 */
	bool Hit(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Damage, const FGameplayTag& Type,
		EigruliaStatus Status = EigruliaStatus::None, float StatusPower = 1.f);

	/** Сервер: влучання по всіх у кулі, кого не закриває стіна. Повертає кількість ворогів, які отримали шкоду */
	int32 Explode(AActor* Causer, UAbilitySystemComponent* Source, const FVector& Center, float Radius, float Damage,
		const FGameplayTag& Type, EigruliaStatus Status = EigruliaStatus::None, AActor* Ignore = nullptr);
}
