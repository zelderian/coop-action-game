#include "igruliaStatus.h"
#include "igrulia.h"
#include "igruliaBalance.h"
#include "igruliaCharacter.h"
#include "igruliaDamage.h"
#include "igruliaEnemy.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Net/UnrealNetwork.h"

EigruliaStatus igruliaAffix::GetStatus(EigruliaAffix Affix)
{
	switch (Affix)
	{
	case EigruliaAffix::Fire:	return EigruliaStatus::Burn;
	case EigruliaAffix::Frost:	return EigruliaStatus::Slow;
	case EigruliaAffix::Bleed:	return EigruliaStatus::Bleed;
	default:					return EigruliaStatus::None;
	}
}

FLinearColor igruliaAffix::GetColor(EigruliaAffix Affix)
{
	switch (Affix)
	{
	case EigruliaAffix::Fire:	return FLinearColor(1.f, 0.15f, 0.f);
	case EigruliaAffix::Frost:	return FLinearColor(0.1f, 0.6f, 1.f);
	case EigruliaAffix::Bleed:	return FLinearColor(0.7f, 0.f, 0.05f);
	default:					return FLinearColor(0.35f, 0.05f, 0.8f);
	}
}

const TCHAR* igruliaAffix::GetName(EigruliaAffix Affix)
{
	switch (Affix)
	{
	case EigruliaAffix::Fire:	return TEXT("FIRE");
	case EigruliaAffix::Frost:	return TEXT("FROST");
	case EigruliaAffix::Bleed:	return TEXT("BLEED");
	default:					return TEXT("");
	}
}

UigruliaStatusComponent::UigruliaStatusComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UigruliaStatusComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UigruliaStatusComponent, Active);
}

void UigruliaStatusComponent::Add(EigruliaStatus Type, UAbilitySystemComponent* Source, float Power)
{
	if (Type == EigruliaStatus::None || !GetOwner()->HasAuthority())
	{
		return;
	}
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	AigruliaEnemy* Enemy = Cast<AigruliaEnemy>(GetOwner());
	const AigruliaCharacter* Hero = Cast<AigruliaCharacter>(GetOwner());
	if ((Enemy && !Enemy->CanFight()) || (Hero && !Hero->IsAlive()))
	{
		return;
	}

	float Duration = 0.f;
	switch (Type)
	{
	case EigruliaStatus::Burn:	Duration = Balance.BurnDuration; break;
	case EigruliaStatus::Slow:	Duration = Balance.SlowDuration; break;
	case EigruliaStatus::Bleed:	Duration = Balance.BleedDuration; break;
	case EigruliaStatus::Freeze:
		// Еліту не заморозити, тільки уповільнити
		if (Enemy && Enemy->IsElite())
		{
			Add(EigruliaStatus::Slow, Source, Power);
			return;
		}
		Duration = Balance.FreezeDuration;
		if (Enemy)
		{
			Enemy->Stun(Duration);
		}
		break;
	case EigruliaStatus::Shock:
		Duration = Balance.ShockDuration;
		if (Enemy && !Enemy->IsElite() && !Has(Type))
		{
			Enemy->Stun(Balance.ShockStagger);
		}
		break;
	default:
		break;
	}

	FigruliaStatusState* State = Active.FindByPredicate([Type](const FigruliaStatusState& Other) { return Other.Type == Type; });
	if (!State)
	{
		State = &Active.AddDefaulted_GetRef();
		State->Type = Type;
		State->NextTick = 0.5f;
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s gets status %s"), *GetNameSafe(GetOwner()), *UEnum::GetValueAsString(Type));
	}
	State->TimeLeft = Duration;
	State->Power = FMath::Max(State->Power, Power);
	State->Source = Source;
}

void UigruliaStatusComponent::Clear()
{
	Active.Reset();
}

bool UigruliaStatusComponent::Has(EigruliaStatus Type) const
{
	return Active.ContainsByPredicate([Type](const FigruliaStatusState& Other) { return Other.Type == Type; });
}

float UigruliaStatusComponent::GetSpeedScale() const
{
	if (Has(EigruliaStatus::Freeze))
	{
		return 0.15f;
	}
	return Has(EigruliaStatus::Slow) ? UigruliaBalance::Get().SlowSpeed : 1.f;
}

float UigruliaStatusComponent::GetDamageTakenScale() const
{
	return Has(EigruliaStatus::Shock) ? 1.f + UigruliaBalance::Get().ShockVulnerability : 1.f;
}

FString UigruliaStatusComponent::Describe() const
{
	FString Result;
	for (const FigruliaStatusState& State : Active)
	{
		const TCHAR* Name = TEXT("");
		switch (State.Type)
		{
		case EigruliaStatus::Burn:		Name = TEXT("BURN "); break;
		case EigruliaStatus::Slow:		Name = TEXT("SLOW "); break;
		case EigruliaStatus::Bleed:		Name = TEXT("BLEED "); break;
		case EigruliaStatus::Freeze:	Name = TEXT("FROZEN "); break;
		case EigruliaStatus::Shock:		Name = TEXT("SHOCK "); break;
		default: break;
		}
		Result += Name;
	}
	return Result;
}

void UigruliaStatusComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!GetOwner()->HasAuthority() || Active.IsEmpty())
	{
		return;
	}

	// Шкода може вбити ціль і очистити список, тому спершу збираємо, потім б'ємо
	struct FTick { float Damage; FGameplayTag Type; TWeakObjectPtr<UAbilitySystemComponent> Source; };
	TArray<FTick, TInlineAllocator<2>> Ticks;
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	for (int32 i = Active.Num() - 1; i >= 0; --i)
	{
		FigruliaStatusState& State = Active[i];
		State.TimeLeft -= DeltaTime;
		State.NextTick -= DeltaTime;
		if (State.NextTick <= 0.f)
		{
			State.NextTick += 0.5f;
			if (State.Type == EigruliaStatus::Burn)
			{
				Ticks.Add({ Balance.BurnDamage * State.Power, igruliaTags::ElementFire(), State.Source });
			}
			else if (State.Type == EigruliaStatus::Bleed)
			{
				Ticks.Add({ Balance.BleedDamage * State.Power, igruliaTags::DamagePhysical(), State.Source });
			}
		}
		if (State.TimeLeft <= 0.f)
		{
			Active.RemoveAt(i);
		}
	}

	UAbilitySystemComponent* Target = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
	for (const FTick& Tick : Ticks)
	{
		// Той, хто наклав стан, міг уже загинути
		igruliaDamage::Apply(Tick.Source.IsValid() ? Tick.Source.Get() : Target, Target, Tick.Damage, Tick.Type, true);
	}
}
