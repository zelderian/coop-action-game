#include "igruliaPlayerState.h"
#include "igrulia.h"
#include "igruliaTags.h"
#include "igruliaAttributeSet.h"
#include "igruliaCharacter.h"
#include "igruliaGA_BasicAttack.h"
#include "igruliaGE_InitStats.h"
#include "igruliaBalance.h"
#include "igruliaKael.h"
#include "igruliaProfile.h"
#include "igruliaRun.h"
#include "AbilitySystemComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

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

	BaseMaxHealth = AttributeSet->GetMaxHealth();
	BaseMaxStamina = AttributeSet->GetMaxStamina();

	// Героїв у команді порівну: перший гравець Каэль, другий Наомі
	if (Hero == EigruliaHero::None)
	{
		int32 Kaels = 0;
		int32 Naomis = 0;
		for (const APlayerState* Other : GetWorld()->GetGameState()->PlayerArray)
		{
			const AigruliaPlayerState* Ally = Cast<AigruliaPlayerState>(Other);
			Kaels += Ally && Ally->Hero == EigruliaHero::Kael;
			Naomis += Ally && Ally->Hero == EigruliaHero::Naomi;
		}
		SetHero(Kaels > Naomis ? EigruliaHero::Naomi : EigruliaHero::Kael);
	}

	if (bTravelled)
	{
		RefreshStats();
		AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetHealthAttribute(), AttributeSet->GetMaxHealth() * TravelHealth);
		AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetManaAttribute(), TravelResource);
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s arrives: %s, level %d, echoes %d, HP %.0f/%.0f"), *GetPlayerName(),
			*UEnum::GetValueAsString(Hero), Level, Echoes.Num(), AttributeSet->GetHealth(), AttributeSet->GetMaxHealth());
	}

	// Тег команди реплікується, щоб клієнти теж знали, хто свій (для інтерфейсу)
	AbilitySystemComponent->AddLooseGameplayTag(igruliaTags::TeamPlayer(), 1, EGameplayTagReplicationState::TagOnly);

	AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(
		UigruliaAttributeSet::GetHealthAttribute()).AddUObject(this, &AigruliaPlayerState::OnHealthChanged);
}

void AigruliaPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);
	AigruliaPlayerState* Next = Cast<AigruliaPlayerState>(PlayerState);
	if (!Next || Hero == EigruliaHero::None)
	{
		return;
	}
	const UigruliaRunSubsystem* Run = GetGameInstance() ? GetGameInstance()->GetSubsystem<UigruliaRunSubsystem>() : nullptr;
	const bool bNewRun = Run && Run->IsNewRun();

	Next->bTravelled = true;
	Next->Hero = Hero;
	Next->Level = Level;
	Next->Xp = Xp;
	Next->SkillPoints = SkillPoints;
	Next->Absorbed = Absorbed;
	// Загиблий або той, кого не встигли підняти, повертається з половиною HP
	const float Fraction = AttributeSet->GetHealth() / FMath::Max(AttributeSet->GetMaxHealth(), 1.f);
	Next->TravelHealth = bNewRun ? 1.f : Fraction > 0.f ? Fraction : 0.5f;
	Next->TravelResource = !bNewRun ? AttributeSet->GetMana() : Hero == EigruliaHero::Naomi ? AttributeSet->GetMaxMana() : 0.f;
	if (!bNewRun)
	{
		Next->Echoes = Echoes;
		Next->Offer = Offer;
		Next->OfferQueue = OfferQueue;
	}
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

void AigruliaPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AigruliaPlayerState, Hero);
	DOREPLIFETIME(AigruliaPlayerState, Level);
	DOREPLIFETIME(AigruliaPlayerState, Xp);
	DOREPLIFETIME(AigruliaPlayerState, SkillPoints);
	DOREPLIFETIME(AigruliaPlayerState, Echoes);
	DOREPLIFETIME(AigruliaPlayerState, Absorbed);
	DOREPLIFETIME_CONDITION(AigruliaPlayerState, Offer, COND_OwnerOnly);
}

// ----- Герой -----

void AigruliaPlayerState::SetHero(EigruliaHero NewHero)
{
	if (!HasAuthority() || Hero == NewHero)
	{
		return;
	}
	Hero = NewHero;
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s plays %s"), *GetPlayerName(), *UEnum::GetValueAsString(Hero));

	// Наомі починає з повною маною, Каэль набирає енергію ударами
	AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetManaAttribute(),
		Hero == EigruliaHero::Naomi ? AttributeSet->GetMaxMana() : 0.f);
	OnRep_Hero();
}

void AigruliaPlayerState::OnRep_Hero()
{
	if (AigruliaCharacter* Character = GetPawn<AigruliaCharacter>())
	{
		Character->ApplyHero();
	}
}

// ----- Рівень -----

int32 AigruliaPlayerState::GetXpToNext() const
{
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	return FMath::Max(Balance.XpFirstLevel + Balance.XpPerLevelGrowth * (Level - 1), 1);
}

void AigruliaPlayerState::AddXp(int32 Amount)
{
	Xp += FMath::Max(Amount, 0);
	while (Xp >= GetXpToNext())
	{
		Xp -= GetXpToNext();
		++Level;
		++SkillPoints;
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s LEVEL UP: %d"), *GetPlayerName(), Level);
		RefreshStats();
	}
}

void AigruliaPlayerState::RefreshStats()
{
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	const float OldHealth = AttributeSet->GetMaxHealth();
	const float NewHealth = BaseMaxHealth + Balance.LevelHealth * (Level - 1) + Balance.EchoHealth * GetEchoStacks(EigruliaEcho::Vitality);
	AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetMaxHealthAttribute(), NewHealth);
	AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetMaxStaminaAttribute(),
		BaseMaxStamina + Balance.EchoStamina * GetEchoStacks(EigruliaEcho::Endurance));

	// Приріст максимуму одразу дає стільки ж HP (тим, хто на ногах)
	if (AttributeSet->GetHealth() > 0.f && NewHealth > OldHealth)
	{
		AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetHealthAttribute(), AttributeSet->GetHealth() + NewHealth - OldHealth);
	}
}

// ----- Відлуння -----

int32 AigruliaPlayerState::GetEchoStacks(EigruliaEcho Echo) const
{
	int32 Count = 0;
	for (const EigruliaEcho Owned : Echoes)
	{
		Count += Owned == Echo;
	}
	return Count;
}

void AigruliaPlayerState::QueueEchoOffer(EigruliaAffix EliteAffix)
{
	OfferQueue.Add(EliteAffix);
	if (Offer.IsEmpty())
	{
		MakeOffer();
	}
}

void AigruliaPlayerState::MakeOffer()
{
	Offer.Reset();
	while (Offer.IsEmpty() && OfferQueue.Num() > 0)
	{
		const EigruliaEcho First = igruliaEcho::FromAffix(OfferQueue[0]);
		OfferQueue.RemoveAt(0);

		TArray<EigruliaEcho> Pool;
		for (uint8 i = 0; i < static_cast<uint8>(EigruliaEcho::Count); ++i)
		{
			const EigruliaEcho Echo = static_cast<EigruliaEcho>(i);
			if (GetEchoStacks(Echo) < UigruliaBalance::Get().EchoMaxStacks)
			{
				Pool.Add(Echo);
			}
		}
		if (Pool.Remove(First) > 0)
		{
			Offer.Add(First);
		}
		while (Offer.Num() < 3 && Pool.Num() > 0)
		{
			const int32 Pick = FMath::RandHelper(Pool.Num());
			Offer.Add(Pool[Pick]);
			Pool.RemoveAt(Pick);
		}
	}
}

void AigruliaPlayerState::Server_ChooseEcho_Implementation(int32 Index)
{
	if (!Offer.IsValidIndex(Index))
	{
		return;
	}
	const EigruliaEcho Chosen = Offer[Index];
	Echoes.Add(Chosen);
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s takes echo %s (x%d)"), *GetPlayerName(), *UEnum::GetValueAsString(Chosen), GetEchoStacks(Chosen));
	RefreshStats();
	MakeOffer();
}

// ----- Поглинуті сили -----

bool AigruliaPlayerState::HasAbsorbed(EigruliaAbsorb Power) const
{
	return Power == EigruliaAbsorb::None || (Absorbed & UigruliaProfile::ToBit(Power)) != 0;
}

void AigruliaPlayerState::Absorb(EigruliaAbsorb Power)
{
	if (!HasAbsorbed(Power))
	{
		Absorbed |= UigruliaProfile::ToBit(Power);
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s ABSORBS %s"), *GetPlayerName(), *UEnum::GetValueAsString(Power));
		Client_Absorbed(Power, Absorbed);
	}
}

void AigruliaPlayerState::Client_Absorbed_Implementation(EigruliaAbsorb Power, uint8 Bits)
{
	UigruliaProfile::SaveAbsorbed(UigruliaProfile::LoadAbsorbed() | Bits);
	const bool bMage = Hero == EigruliaHero::Naomi;
	Notice = Power == EigruliaAbsorb::DarkWave ? (bMage ? TEXT("ABSORBED: Dark Wave, a new spell in your book") : TEXT("ABSORBED: Dark Wave, press F"))
		: (bMage ? TEXT("ABSORBED: Shadow Veil, a new spell in your book") : TEXT("ABSORBED: Shadow Dash, press C"));
	NoticeEnds = GetWorld()->GetTimeSeconds() + 7.0;
}

FString AigruliaPlayerState::GetNotice() const
{
	return GetWorld()->GetTimeSeconds() < NoticeEnds ? Notice : FString();
}

// ----- Множники -----

float AigruliaPlayerState::GetDamageScale() const
{
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	float Scale = 1.f + Balance.LevelDamage * (Level - 1) + Balance.EchoDamage * GetEchoStacks(EigruliaEcho::Strength);
	const AigruliaCharacter* Character = GetPawn<AigruliaCharacter>();
	if (Character && Hero == EigruliaHero::Kael)
	{
		Scale *= Character->GetKael()->GetDamageScale();
	}
	return Scale;
}

float AigruliaPlayerState::GetAffixPower(EigruliaAffix Affix) const
{
	const int32 Stacks = GetEchoStacks(igruliaEcho::FromAffix(Affix));
	return Stacks > 0 ? 1.f + UigruliaBalance::Get().EchoAffixStack * (Stacks - 1) : 0.f;
}

float AigruliaPlayerState::GetSkillScale() const
{
	return 1.f + UigruliaBalance::Get().EchoSkill * GetEchoStacks(EigruliaEcho::Skill);
}

float AigruliaPlayerState::GetResourceScale() const
{
	return 1.f + UigruliaBalance::Get().EchoResource * GetEchoStacks(EigruliaEcho::Resource);
}

void AigruliaPlayerState::HandleKill()
{
	const float Heal = UigruliaBalance::Get().EchoHealOnKill * GetEchoStacks(EigruliaEcho::Reaping);
	if (Heal > 0.f && AttributeSet->GetHealth() > 0.f)
	{
		AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetHealthAttribute(), AttributeSet->GetHealth() + Heal);
	}
	if (AigruliaCharacter* Character = GetPawn<AigruliaCharacter>())
	{
		Character->GetKael()->HandleKill();
	}
}
