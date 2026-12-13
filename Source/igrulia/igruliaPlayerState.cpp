#include "igruliaPlayerState.h"
#include "igrulia.h"
#include "igruliaTags.h"
#include "igruliaAttributeSet.h"
#include "igruliaCharacter.h"
#include "igruliaGA_BasicAttack.h"
#include "igruliaGE_InitStats.h"
#include "AbilitySystemComponent.h"

AigruliaPlayerState::AigruliaPlayerState()
{
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	// Mixed: власник отримує повні дані ефектів, решта мінімум (рекомендовано для гравців)
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	AttributeSet = CreateDefaultSubobject<UigruliaAttributeSet>(TEXT("AttributeSet"));

	// PlayerState за замовчуванням оновлюється рідко, а HP має приходити швидко
	SetNetUpdateFrequency(100.f);

	StartupAbilities.Add(UigruliaGA_BasicAttack::StaticClass());
	InitStatsEffect = UigruliaGE_InitStats::StaticClass();
}

UAbilitySystemComponent* AigruliaPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AigruliaPlayerState::InitializeAbilitySystem()
{
	if (!HasAuthority() || bAbilitySystemInitialized || !AbilitySystemComponent)
	{
		return;
	}
	bAbilitySystemInitialized = true;

	for (const TSubclassOf<UGameplayAbility>& AbilityClass : StartupAbilities)
	{
		if (AbilityClass)
		{
			AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, INDEX_NONE, this));
		}
	}

	if (InitStatsEffect)
	{
		const FGameplayEffectContextHandle Context = AbilitySystemComponent->MakeEffectContext();
		const FGameplayEffectSpecHandle Spec = AbilitySystemComponent->MakeOutgoingSpec(InitStatsEffect, 1.f, Context);
		if (Spec.IsValid())
		{
			AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
		}
	}

	// Тег команди реплікується, щоб клієнти теж знали, хто свій (для інтерфейсу)
	AbilitySystemComponent->AddLooseGameplayTag(igruliaTags::TeamPlayer(), 1, EGameplayTagReplicationState::TagOnly);

	AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(
		UigruliaAttributeSet::GetHealthAttribute()).AddUObject(this, &AigruliaPlayerState::OnHealthChanged);
}

void AigruliaPlayerState::RestoreFullHealth()
{
	if (HasAuthority() && AbilitySystemComponent && AttributeSet)
	{
		AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetHealthAttribute(), AttributeSet->GetMaxHealth());
	}
}

void AigruliaPlayerState::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s Health %.0f -> %.0f"),
		*GetPlayerName(), Data.OldValue, Data.NewValue);

	// Мертве тіло вже не належить гравцю (GetPawn порожній), тож сюди потрапляє тільки живе або в нокауті
	if (AigruliaCharacter* Character = GetPawn<AigruliaCharacter>())
	{
		Character->HandleHealthChanged(Data.OldValue, Data.NewValue);
	}
}
