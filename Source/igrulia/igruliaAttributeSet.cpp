#include "igruliaAttributeSet.h"
#include "Net/UnrealNetwork.h"
#include "GameplayEffectExtension.h"
#include "igruliaCharacter.h"
#include "igruliaEnemy.h"
#include "igruliaTags.h"

UigruliaAttributeSet::UigruliaAttributeSet()
{
	// Початкові значення (пізніше винесемо в Gameplay Effect / Data Asset)
	InitMaxHealth(100.f);
	InitHealth(100.f);
	InitMaxStamina(100.f);
	InitStamina(100.f);
	InitMaxMana(100.f);
	InitMana(0.f);
}

void UigruliaAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UigruliaAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UigruliaAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UigruliaAttributeSet, Stamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UigruliaAttributeSet, MaxStamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UigruliaAttributeSet, Mana, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UigruliaAttributeSet, MaxMana, COND_None, REPNOTIFY_Always);
}

void UigruliaAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	// Не даємо HP та витривалості вийти за межі 0..Max
	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetStaminaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxStamina());
	}
	else if (Attribute == GetManaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxMana());
	}
}

bool UigruliaAttributeSet::PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data)
{
	// Тип шкоди, щит ворога, блок і ухилення гравця, шок
	if (Data.EvaluatedData.Attribute == GetHealthAttribute() && Data.EvaluatedData.Magnitude < 0.f)
	{
		FGameplayTagContainer Types;
		Data.EffectSpec.GetAllAssetTags(Types);
		AActor* Avatar = Data.Target.GetAvatarActor();
		UAbilitySystemComponent* Attacker = Data.EffectSpec.GetEffectContext().GetInstigatorAbilitySystemComponent();
		if (AigruliaEnemy* Enemy = Cast<AigruliaEnemy>(Avatar))
		{
			Data.EvaluatedData.Magnitude *= Enemy->GetIncomingDamageScale(Types, Attacker);
		}
		else if (AigruliaCharacter* Character = Cast<AigruliaCharacter>(Avatar))
		{
			Data.EvaluatedData.Magnitude *= Character->GetIncomingDamageScale(Types, Attacker, -Data.EvaluatedData.Magnitude);
		}
	}
	return Super::PreGameplayEffectExecute(Data);
}

void UigruliaAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	// Після ефектів (шкода, лікування) повертаємо значення в межі 0..Max
	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		// Гравець у нокауті: HP уже 0, шкода скорочує таймер кровотечі
		if (Data.EvaluatedData.Magnitude < 0.f && Data.Target.HasMatchingGameplayTag(igruliaTags::StateDowned()))
		{
			if (AigruliaCharacter* Character = Cast<AigruliaCharacter>(Data.Target.GetAvatarActor()))
			{
				Character->HandleDamageWhileDowned(-Data.EvaluatedData.Magnitude);
			}
		}
		SetHealth(FMath::Clamp(GetHealth(), 0.f, GetMaxHealth()));
	}
	else if (Data.EvaluatedData.Attribute == GetStaminaAttribute())
	{
		SetStamina(FMath::Clamp(GetStamina(), 0.f, GetMaxStamina()));
	}
}

void UigruliaAttributeSet::OnRep_Health(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UigruliaAttributeSet, Health, OldValue);
}

void UigruliaAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UigruliaAttributeSet, MaxHealth, OldValue);
}

void UigruliaAttributeSet::OnRep_Stamina(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UigruliaAttributeSet, Stamina, OldValue);
}

void UigruliaAttributeSet::OnRep_MaxStamina(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UigruliaAttributeSet, MaxStamina, OldValue);
}

void UigruliaAttributeSet::OnRep_Mana(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UigruliaAttributeSet, Mana, OldValue);
}

void UigruliaAttributeSet::OnRep_MaxMana(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UigruliaAttributeSet, MaxMana, OldValue);
}
