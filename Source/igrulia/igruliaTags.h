// Теги, які використовуються в коді, і перевірка команд (свій / чужий)

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "AbilitySystemComponent.h"

namespace igruliaTags
{
	inline const FGameplayTag& StateDead()    { static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName("State.Dead"));    return Tag; }
	inline const FGameplayTag& StateDowned()  { static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName("State.Downed"));  return Tag; }
	inline const FGameplayTag& TeamPlayer()   { static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName("Team.Player"));   return Tag; }
	inline const FGameplayTag& TeamEnemy()    { static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName("Team.Enemy"));    return Tag; }
	inline const FGameplayTag& DataDamage()   { static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName("Data.Damage"));   return Tag; }
	inline const FGameplayTag& DamagePhysical()   { static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName("Damage.Physical"));   return Tag; }
	inline const FGameplayTag& DamageStatus()     { static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName("Damage.Status"));     return Tag; }
	inline const FGameplayTag& ElementFire()      { static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName("Element.Fire"));      return Tag; }
	inline const FGameplayTag& ElementFrost()     { static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName("Element.Frost"));     return Tag; }
	inline const FGameplayTag& ElementLightning() { static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName("Element.Lightning")); return Tag; }
	inline const FGameplayTag& AttackBasic()  { static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName("Ability.Attack.Basic")); return Tag; }

	/** Чи в одній команді. Гравці й призви Мага мають Team.Player, вороги й манекен Team.Enemy */
	inline bool AreAllies(const UAbilitySystemComponent* A, const UAbilitySystemComponent* B)
	{
		if (!A || !B)
		{
			return false;
		}
		return (A->HasMatchingGameplayTag(TeamPlayer()) && B->HasMatchingGameplayTag(TeamPlayer()))
			|| (A->HasMatchingGameplayTag(TeamEnemy()) && B->HasMatchingGameplayTag(TeamEnemy()));
	}
}
