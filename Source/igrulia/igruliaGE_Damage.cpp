#include "igruliaGE_Damage.h"
#include "igruliaAttributeSet.h"
#include "GameplayTagContainer.h"

UigruliaGE_Damage::UigruliaGE_Damage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FSetByCallerFloat SetByCaller;
	SetByCaller.DataTag = FGameplayTag::RequestGameplayTag(FName("Data.Damage"));

	FGameplayModifierInfo Info;
	Info.Attribute = UigruliaAttributeSet::GetHealthAttribute();
	Info.ModifierOp = EGameplayModOp::Additive;
	Info.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);

	Modifiers.Add(Info);
}
