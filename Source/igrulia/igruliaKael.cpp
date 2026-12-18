#include "igruliaKael.h"
#include "igrulia.h"
#include "igruliaAttributeSet.h"
#include "igruliaBalance.h"
#include "igruliaCharacter.h"
#include "igruliaDamage.h"
#include "igruliaFx.h"
#include "igruliaPlayerState.h"
#include "igruliaScythe.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimSequence.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

UigruliaKaelComponent::UigruliaKaelComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);

	static ConstructorHelpers::FObjectFinder<UAnimSequence> Attack1(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Attack2(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Attack3(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_03.MM_Attack_03"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Charged(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack"));

	const auto Add = [](TArray<FigruliaAttackMove>& To, UAnimSequence* Sequence, float Damage, float Reach, float HalfAngle, float HitTime, float Duration, int32 MinLevel = 1)
	{
		FigruliaAttackMove& Move = To.AddDefaulted_GetRef();
		Move.Sequence = Sequence;
		Move.Damage = Damage;
		Move.Reach = Reach;
		Move.HalfAngle = HalfAngle;
		Move.HitTime = HitTime;
		Move.Duration = Duration;
		Move.MinLevel = MinLevel;
	};
	Add(ScytheMoves, Attack1.Object, 18.f, 230.f, 65.f, 0.2f, 0.45f);
	Add(ScytheMoves, Attack2.Object, 20.f, 230.f, 65.f, 0.2f, 0.45f);
	Add(ScytheMoves, Attack3.Object, 30.f, 260.f, 50.f, 0.3f, 0.65f);
	// Четвертий удар відкривається на 3 рівні: косою навколо себе
	Add(ScytheMoves, Charged.Object, 36.f, 290.f, 180.f, 0.35f, 0.8f, 3);

	Add(FistMoves, Attack1.Object, 8.f, 160.f, 55.f, 0.15f, 0.35f);
	Add(FistMoves, Attack2.Object, 8.f, 160.f, 55.f, 0.15f, 0.35f);
	Add(FistMoves, Attack3.Object, 12.f, 170.f, 55.f, 0.2f, 0.5f);
}

void UigruliaKaelComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UigruliaKaelComponent, Scythe);
	DOREPLIFETIME_CONDITION(UigruliaKaelComponent, bBlocking, COND_SkipOwner);
	DOREPLIFETIME(UigruliaKaelComponent, Curse);
	DOREPLIFETIME(UigruliaKaelComponent, bHungry);
}

AigruliaCharacter* UigruliaKaelComponent::GetHero() const
{
	return Cast<AigruliaCharacter>(GetOwner());
}

bool UigruliaKaelComponent::HasScythe() const
{
	return Scythe && Scythe->IsInHand();
}

void UigruliaKaelComponent::Refresh()
{
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	const bool bKael = GetHero()->GetHero() == EigruliaHero::Kael;
	if (bKael && !Scythe)
	{
		FActorSpawnParameters Params;
		Params.Owner = GetOwner();
		Params.Instigator = GetHero();
		Scythe = GetWorld()->SpawnActor<AigruliaScythe>(GetOwner()->GetActorLocation(), FRotator::ZeroRotator, Params);
	}
	else if (!bKael && Scythe)
	{
		Scythe->Destroy();
		Scythe = nullptr;
		bBlocking = false;
		Curse = 0.f;
		bHungry = false;
		HungerLeft = 0.f;
	}
}

void UigruliaKaelComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Scythe && GetOwner()->HasAuthority())
	{
		Scythe->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

void UigruliaKaelComponent::ResetScythe()
{
	if (Scythe && !Scythe->IsInHand())
	{
		Scythe->ReturnToHand();
	}
}

// ----- Комбо -----

FigruliaAttackMove UigruliaKaelComponent::NextMove()
{
	const bool bScythe = HasScythe();
	const TArray<FigruliaAttackMove>& Moves = bScythe ? ScytheMoves : FistMoves;
	const AigruliaPlayerState* Player = GetHero()->GetPlayerState<AigruliaPlayerState>();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now > ComboEnds || bScythe != bComboScythe || !Moves.IsValidIndex(ComboStep) || (Player && Moves[ComboStep].MinLevel > Player->GetLevel()))
	{
		ComboStep = 0;
	}
	bComboScythe = bScythe;

	FigruliaAttackMove Move = Moves[ComboStep++];
	if (bHungry)
	{
		// Голод коси: удари швидші
		Move.HitTime *= 0.75f;
		Move.Duration *= 0.75f;
	}
	ComboEnds = Now + Move.Duration + ComboWindow;
	return Move;
}

void UigruliaKaelComponent::HandleHits(int32 Count)
{
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	AddEnergy((bComboScythe ? Balance.EnergyPerHit : Balance.EnergyPerFistHit) * Count);
	if (bComboScythe && Count > 0)
	{
		AddCurse(Balance.CursePerHit);
	}
}

void UigruliaKaelComponent::HandleKill()
{
	if (GetHero()->GetHero() != EigruliaHero::Kael)
	{
		return;
	}
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	const double Now = GetWorld()->GetTimeSeconds();
	KillTimes.Add(Now);
	KillTimes.RemoveAll([&](double Time) { return Now - Time > Balance.HungerWindow; });
	if (KillTimes.Num() >= Balance.HungerKills)
	{
		KillTimes.Reset();
		bHungry = true;
		HungerLeft = Balance.HungerDuration;
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s scythe HUNGER"), *GetOwner()->GetName());
	}
}

// ----- Прокляття й енергія -----

void UigruliaKaelComponent::AddCurse(float Amount)
{
	CurseQuiet = 0.f;
	if (!bHungry) // сита коса господаря не чіпає
	{
		Curse = FMath::Clamp(Curse + Amount, 0.f, 100.f);
	}
}

void UigruliaKaelComponent::AddEnergy(float Amount)
{
	UAbilitySystemComponent* ASC = GetHero()->GetAbilitySystemComponent();
	const AigruliaPlayerState* Player = GetHero()->GetPlayerState<AigruliaPlayerState>();
	if (ASC && Player && Amount != 0.f)
	{
		const float Gain = Amount > 0.f ? Amount * Player->GetResourceScale() : Amount;
		ASC->SetNumericAttributeBase(UigruliaAttributeSet::GetManaAttribute(), Player->GetAttributeSet()->GetMana() + Gain);
	}
}

float UigruliaKaelComponent::GetDamageScale() const
{
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	return (1.f + Balance.CurseDamage * Curse / 100.f) * (bHungry ? 1.f + Balance.HungerDamage : 1.f);
}

float UigruliaKaelComponent::GetControlScale() const
{
	const float Danger = UigruliaBalance::Get().CurseDanger;
	return Curse > Danger ? FMath::GetMappedRangeValueClamped(FVector2f(Danger, 100.f), FVector2f(0.7f, 0.3f), Curse) : 1.f;
}

void UigruliaKaelComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Пробитий блок або нокаут: опускається на всіх машинах однаково
	if (bBlocking && !GetHero()->CanAct())
	{
		bBlocking = false;
	}
	if (!GetOwner()->HasAuthority() || GetHero()->GetHero() != EigruliaHero::Kael)
	{
		return;
	}
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	CurseQuiet += DeltaTime;
	if (CurseQuiet > Balance.CurseDelay && Curse > 0.f)
	{
		Curse = FMath::Max(Curse - Balance.CurseDecay * DeltaTime, 0.f);
	}
	if (bHungry)
	{
		HungerLeft -= DeltaTime;
		bHungry = HungerLeft > 0.f;
	}
}

// ----- Блок -----

void UigruliaKaelComponent::SetBlocking(bool bBlock)
{
	if (bBlock && (!GetHero()->CanAct() || GetHero()->GetHero() != EigruliaHero::Kael))
	{
		return;
	}
	if (bBlocking != bBlock)
	{
		bBlocking = bBlock; // швидкість міняється одразу, без затримки мережі
		if (!GetOwner()->HasAuthority())
		{
			Server_SetBlocking(bBlock);
		}
	}
}

void UigruliaKaelComponent::Server_SetBlocking_Implementation(bool bBlock)
{
	bBlocking = bBlock && GetHero()->CanAct() && GetHero()->GetHero() == EigruliaHero::Kael;
}

float UigruliaKaelComponent::TryBlock(const AActor* Attacker, float Damage)
{
	if (!bBlocking || !Attacker || Attacker == GetOwner())
	{
		return 1.f;
	}
	// Закриває тільки спереду, 150 градусів
	const FVector ToAttacker = (Attacker->GetActorLocation() - GetOwner()->GetActorLocation()).GetSafeNormal2D();
	if (FVector::DotProduct(GetOwner()->GetActorForwardVector(), ToAttacker) < 0.26f)
	{
		return 1.f;
	}

	const UigruliaBalance& Balance = UigruliaBalance::Get();
	const float Cost = Damage * Balance.BlockCostPerDamage * (HasScythe() ? 1.f : 1.5f);
	const float Stamina = GetHero()->GetStamina();
	GetHero()->SpendStamina(Cost);
	if (Cost <= Stamina)
	{
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s BLOCKS %.0f, stamina %.0f"), *GetOwner()->GetName(), Damage, Stamina - Cost);
		return 0.f;
	}

	// Витривалості не вистачило: блок пробито, проходить решта шкоди
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s block BROKEN"), *GetOwner()->GetName());
	bBlocking = false;
	GetHero()->Stun(Balance.BlockBrokenStun);
	return 1.f - Stamina / Cost;
}

// ----- Коса -----

void UigruliaKaelComponent::ThrowOrRecall()
{
	if (GetHero()->CanAct())
	{
		Server_ThrowOrRecall(GetHero()->GetAimPoint());
	}
}

void UigruliaKaelComponent::Server_ThrowOrRecall_Implementation(FVector_NetQuantize AimPoint)
{
	if (!Scythe || !GetHero()->CanAct())
	{
		return;
	}
	if (Scythe->IsInHand())
	{
		Scythe->Throw(AimPoint);
		AddCurse(UigruliaBalance::Get().CursePerThrow);
	}
	else
	{
		Scythe->Recall();
	}
}

void UigruliaKaelComponent::Overload()
{
	if (GetHero()->CanAct())
	{
		Server_Overload();
	}
}

void UigruliaKaelComponent::Server_Overload_Implementation()
{
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	const AigruliaPlayerState* Player = GetHero()->GetPlayerState<AigruliaPlayerState>();
	if (!Scythe || !Player || !GetHero()->CanAct() || Player->GetAttributeSet()->GetMana() < Balance.OverloadCost)
	{
		return;
	}
	AddEnergy(-Balance.OverloadCost);
	AddCurse(Balance.CursePerOverload);

	// Вибухає там, де коса: у руці, в тілі ворога чи в землі
	const FVector Center = Scythe->IsInHand() ? GetOwner()->GetActorLocation() : Scythe->GetActorLocation();
	AigruliaFx::Burst(GetWorld(), Center, Balance.OverloadRadius, FLinearColor(0.8f, 0.05f, 0.6f), 0.45f);
	const int32 Hits = igruliaDamage::Explode(Scythe, GetHero()->GetAbilitySystemComponent(), Center, Balance.OverloadRadius,
		Balance.OverloadDamage * Player->GetSkillScale(), igruliaTags::DamagePhysical());
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s OVERLOAD hits %d"), *GetOwner()->GetName(), Hits);
}
