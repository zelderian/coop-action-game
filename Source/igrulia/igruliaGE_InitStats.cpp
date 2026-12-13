#include "igruliaGE_InitStats.h"
#include "igruliaAttributeSet.h"

namespace
{
	FGameplayModifierInfo MakeOverride(const FGameplayAttribute& Attribute, float Value)
	{
		FGameplayModifierInfo Info;
		Info.Attribute = Attribute;
		Info.ModifierOp = EGameplayModOp::Override;
		Info.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Value));
		return Info;
	}
}

UigruliaGE_InitStats::UigruliaGE_InitStats()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	// Спершу максимуми, потім поточні значення (інакше спрацює обмеження 0..Max)
	Modifiers.Add(MakeOverride(UigruliaAttributeSet::GetMaxHealthAttribute(), 100.f));
	Modifiers.Add(MakeOverride(UigruliaAttributeSet::GetHealthAttribute(), 100.f));
	Modifiers.Add(MakeOverride(UigruliaAttributeSet::GetMaxStaminaAttribute(), 100.f));
	Modifiers.Add(MakeOverride(UigruliaAttributeSet::GetStaminaAttribute(), 100.f));
}
