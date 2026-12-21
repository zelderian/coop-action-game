#include "igruliaKael.h"
#include "igrulia.h"
#include "igruliaAttributeSet.h"
#include "igruliaBalance.h"
#include "igruliaCharacter.h"
#include "igruliaDamage.h"
#include "igruliaDarkWave.h"
#include "igruliaEnemy.h"
#include "igruliaFx.h"
#include "igruliaMovementComponent.h"
#include "igruliaPlayerState.h"
#include "igruliaScythe.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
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

	// З ривка: широкий помах на ходу. У повітрі: косою навколо себе
	TArray<FigruliaAttackMove> Dash;
	Add(Dash, Attack2.Object, 26.f, 280.f, 110.f, 0.1f, 0.35f);
	DashMove = Dash[0];
	Add(AirMoves, Attack1.Object, 18.f, 250.f, 180.f, 0.15f, 0.35f);
	Add(AirMoves, Attack2.Object, 22.f, 250.f, 180.f, 0.15f, 0.4f);

	ThrowAnim = Attack1.Object;
	PlungeAnim = Charged.Object;
}

void UigruliaKaelComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UigruliaKaelComponent, Scythe);
	DOREPLIFETIME_CONDITION(UigruliaKaelComponent, bBlocking, COND_SkipOwner);
	DOREPLIFETIME(UigruliaKaelComponent, Curse);
	DOREPLIFETIME(UigruliaKaelComponent, bHungry);
	DOREPLIFETIME(UigruliaKaelComponent, InfusedLeft);
	DOREPLIFETIME_CONDITION(UigruliaKaelComponent, StepCooldownLeft, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UigruliaKaelComponent, WaveCooldownLeft, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UigruliaKaelComponent, ShadowCooldownLeft, COND_OwnerOnly);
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
		InfusedLeft = 0.f;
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

	// Удар з ривка і удари в повітрі не рвуть серію на землі
	const UigruliaMovementComponent* Movement = Cast<UigruliaMovementComponent>(GetHero()->GetCharacterMovement());
	FigruliaAttackMove Move;
	if (bScythe && Movement->JustDodged())
	{
		Move = DashMove;
	}
	else if (bScythe && Movement->IsFalling())
	{
		Move = AirMoves[AirStep++ % AirMoves.Num()];
	}
	else
	{
		Move = Moves[ComboStep++];
	}
	if (bScythe && IsInfused())
	{
		Move.Reach *= UigruliaBalance::Get().InfuseReach;
	}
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
	if (Count > 0)
	{
		CounterUntil = -1.0;
	}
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
	const bool bCounter = GetWorld()->GetTimeSeconds() < CounterUntil;
	return (1.f + Balance.CurseDamage * Curse / 100.f) * (bHungry ? 1.f + Balance.HungerDamage : 1.f)
		* (IsInfused() ? 1.f + Balance.InfuseDamage : 1.f) * (bCounter ? 1.f + Balance.CounterDamage : 1.f);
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
		BlockEnded = GetWorld()->GetTimeSeconds();
	}
	if (!GetOwner()->HasAuthority() || GetHero()->GetHero() != EigruliaHero::Kael)
	{
		return;
	}
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	InfusedLeft = FMath::Max(InfusedLeft - DeltaTime, 0.f);
	StepCooldownLeft = FMath::Max(StepCooldownLeft - DeltaTime, 0.f);
	WaveCooldownLeft = FMath::Max(WaveCooldownLeft - DeltaTime, 0.f);
	ShadowCooldownLeft = FMath::Max(ShadowCooldownLeft - DeltaTime, 0.f);
	const bool bPlunging = Cast<UigruliaMovementComponent>(GetHero()->GetCharacterMovement())->bPlunging;
	if (bPlunging && !bWasPlunging)
	{
		PlungeFromZ = GetOwner()->GetActorLocation().Z;
		Multicast_Play(PlungeAnim, 0.1f, 0.8f);
	}
	bWasPlunging = bPlunging;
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
		if (bBlock && GetHero()->IsAttackActive())
		{
			GetHero()->InterruptAttack(); // удар можна обірвати блоком
		}
		(bBlock ? BlockStarted : BlockEnded) = GetWorld()->GetTimeSeconds();
		if (!GetOwner()->HasAuthority())
		{
			Server_SetBlocking(bBlock);
		}
	}
}

void UigruliaKaelComponent::Server_SetBlocking_Implementation(bool bBlock)
{
	const bool bNew = bBlock && GetHero()->CanAct() && GetHero()->GetHero() == EigruliaHero::Kael;
	if (bNew != bBlocking)
	{
		bBlocking = bNew;
		(bNew ? BlockStarted : BlockEnded) = GetWorld()->GetTimeSeconds();
	}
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
	// Блок в останню мить відбиває удар. Часте клацання не допоможе: між блоками потрібна пауза
	if (GetWorld()->GetTimeSeconds() - BlockStarted < Balance.ParryWindow && BlockStarted - BlockEnded > 0.5)
	{
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s PARRY"), *GetOwner()->GetName());
		AddEnergy(Balance.PerfectEnergy);
		CounterUntil = GetWorld()->GetTimeSeconds() + Balance.CounterTime;
		AigruliaFx::Burst(GetWorld(), GetOwner()->GetActorLocation() + ToAttacker * 70.f + FVector(0.f, 0.f, 30.f), 50.f, FLinearColor(1.f, 0.8f, 0.3f), 0.2f);
		Client_Callout(TEXT("PARRY"));
		// Оглушення після удару, а не посеред його розрахунку
		AigruliaEnemy* Enemy = const_cast<AigruliaEnemy*>(Cast<AigruliaEnemy>(Attacker));
		if (Enemy && FVector::Dist(Enemy->GetActorLocation(), GetOwner()->GetActorLocation()) < 400.f)
		{
			GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Enemy, [Enemy]()
			{
				Enemy->HandleParried();
			}));
		}
		return 0.f;
	}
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
		Multicast_Play(ThrowAnim, 0.2f, 1.6f);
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

// ----- Насичення коси енергією -----

void UigruliaKaelComponent::TickEnergyKey(bool bDown)
{
	constexpr float HoldTime = 0.3f;
	if (bDown)
	{
		EnergyKeyHeld += GetWorld()->GetDeltaSeconds();
		if (EnergyKeyHeld >= HoldTime && !bEnergyKeyUsed)
		{
			bEnergyKeyUsed = true;
			if (GetHero()->CanAct())
			{
				Server_Infuse();
			}
		}
		return;
	}
	if (EnergyKeyHeld > 0.f && !bEnergyKeyUsed)
	{
		Overload();
	}
	EnergyKeyHeld = 0.f;
	bEnergyKeyUsed = false;
}

void UigruliaKaelComponent::Server_Infuse_Implementation()
{
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	const AigruliaPlayerState* Player = GetHero()->GetPlayerState<AigruliaPlayerState>();
	if (!Scythe || !Player || !GetHero()->CanAct() || Player->GetAttributeSet()->GetMana() < Balance.InfuseCost)
	{
		return;
	}
	AddEnergy(-Balance.InfuseCost);
	AddCurse(Balance.CursePerThrow);
	InfusedLeft = Balance.InfuseTime;
	AigruliaFx::Burst(GetWorld(), Scythe->IsInHand() ? GetOwner()->GetActorLocation() : Scythe->GetActorLocation(), 130.f, FLinearColor(0.8f, 0.05f, 0.6f), 0.3f);
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s INFUSES scythe"), *GetOwner()->GetName());
}

// ----- Крок до коси і удар униз -----

float UigruliaKaelComponent::GetPlungeCooldown() const
{
	return FMath::Max(static_cast<float>(PlungeReady - GetWorld()->GetTimeSeconds()), 0.f);
}

bool UigruliaKaelComponent::IsScytheInStepRange() const
{
	return Scythe && FVector::Dist(GetOwner()->GetActorLocation(), Scythe->GetActorLocation()) <= UigruliaBalance::Get().StepRange;
}

void UigruliaKaelComponent::StepOrPlunge()
{
	AigruliaCharacter* Hero = GetHero();
	UigruliaMovementComponent* Movement = Cast<UigruliaMovementComponent>(Hero->GetCharacterMovement());
	if (!Hero->CanAct())
	{
		return;
	}
	if (!HasScythe())
	{
		if (Hero->GetStamina() >= UigruliaBalance::Get().StepCost && GetStepCooldown() <= 0.f)
		{
			Server_StepToScythe();
		}
	}
	else if (Movement->IsFalling() && !Movement->bPlunging && GetPlungeCooldown() <= 0.f)
	{
		Hero->InterruptAttack();
		Movement->bPlunging = true;
		PlungeReady = GetWorld()->GetTimeSeconds() + UigruliaBalance::Get().PlungeCooldown;
	}
}

void UigruliaKaelComponent::HandlePlungeLanded()
{
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	const AigruliaPlayerState* Player = GetHero()->GetPlayerState<AigruliaPlayerState>();
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Player || !GetHero()->CanAct() || !HasScythe() || Now < PlungeLandReady)
	{
		return;
	}
	PlungeLandReady = Now + Balance.PlungeCooldown * 0.7; // запас на затримку мережі

	const FVector Center = GetOwner()->GetActorLocation();
	const float Height = bWasPlunging ? FMath::Clamp((PlungeFromZ - Center.Z) / 1000.f, 0.f, 1.f) : 0.f;
	const FVector Feet = Center - FVector(0.f, 0.f, GetHero()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 5.f);
	TArray<AigruliaEnemy*> Near;
	for (TActorIterator<AigruliaEnemy> It(GetWorld()); It; ++It)
	{
		if (It->CanFight() && FVector::Dist(It->GetActorLocation(), Center) < Balance.PlungeRadius
			&& !GetWorld()->LineTraceTestByObjectType(Center, It->GetActorLocation(), FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			Near.Add(*It);
		}
	}
	const int32 Hits = igruliaDamage::Explode(Scythe, GetHero()->GetAbilitySystemComponent(), Center, Balance.PlungeRadius,
		Balance.PlungeDamage * (1.f + Balance.PlungeHeightBonus * Height) * Player->GetSkillScale(), igruliaTags::DamagePhysical());
	for (AigruliaEnemy* Enemy : Near)
	{
		Enemy->Stun(Balance.PlungeStun); // загиблих і еліт не чіпає
	}
	FigruliaFxData Ring;
	Ring.Shape = EigruliaFxShape::Ring;
	Ring.Size = Balance.PlungeRadius;
	Ring.Color = FLinearColor(0.6f, 0.05f, 0.8f);
	AigruliaFx::Spawn(GetWorld(), Feet, Ring);
	bComboScythe = true;
	HandleHits(Hits);
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s PLUNGE hits %d, height %.2f"), *GetOwner()->GetName(), Hits, Height);
}

bool UigruliaKaelComponent::FindStepSpot(FVector& OutLocation) const
{
	const AActor* Target = Scythe->GetStuckTarget();
	const FVector Anchor = Target ? Target->GetActorLocation() : Scythe->GetActorLocation();
	const FVector Back = (GetOwner()->GetActorLocation() - Anchor).GetSafeNormal2D();
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);

	// Спершу з того боку, звідки прийшов: камера не губить ворога. Далі навколо
	for (const float Turn : { 0.f, 45.f, -45.f, 90.f, -90.f, 180.f })
	{
		FVector Spot = Anchor + Back.RotateAngleAxis(Turn, FVector::UpVector) * (Target ? 120.f : 40.f);
		if (!GetWorld()->FindTeleportSpot(GetOwner(), Spot, GetOwner()->GetActorRotation())
			|| GetWorld()->LineTraceTestByObjectType(Anchor, Spot, Static))
		{
			continue;
		}
		// Під ногами має бути підлога, по якій можна ходити: за межі рівня портал не веде
		FHitResult Floor;
		FNavLocation OnNav;
		if (GetWorld()->LineTraceSingleByObjectType(Floor, Spot, Spot - FVector(0.f, 0.f, 3000.f), Static)
			&& (!Nav || Nav->ProjectPointToNavigation(Floor.ImpactPoint, OnNav, FVector(200.f, 200.f, 200.f))))
		{
			OutLocation = Spot;
			return true;
		}
	}
	return false;
}

void UigruliaKaelComponent::Server_StepToScythe_Implementation()
{
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	AigruliaCharacter* Hero = GetHero();
	if (!Scythe || Scythe->IsInHand() || !Hero->CanAct() || Hero->GetStamina() < Balance.StepCost || StepCooldownLeft > 0.f)
	{
		return;
	}
	if (!IsScytheInStepRange())
	{
		Client_Callout(TEXT("scythe is too far"));
		return;
	}
	FVector Spot;
	if (!FindStepSpot(Spot))
	{
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s portal step: NO SPOT"), *Hero->GetName());
		Client_Callout(TEXT("no room there"));
		return;
	}
	const FLinearColor PortalColor(0.45f, 0.05f, 1.f);
	AigruliaEnemy* Enemy = Cast<AigruliaEnemy>(Scythe->GetStuckTarget());
	// Спіймав косу на льоту: летить далі разом з нею
	const FVector Flight = Scythe->IsFlying() ? Scythe->GetFlightDirection() * 700.f + FVector(0.f, 0.f, 250.f) : FVector::ZeroVector;

	AigruliaFx::Burst(GetWorld(), Hero->GetActorLocation(), 60.f, PortalColor, 0.2f);
	Hero->SpendStamina(Balance.StepCost);
	StepCooldownLeft = Balance.StepCooldown;
	AddCurse(Balance.CursePerThrow);
	Hero->MakeInvulnerable(Balance.StepInvulnerable);
	const FRotator Facing = Enemy ? FRotator(0.f, (Enemy->GetActorLocation() - Spot).Rotation().Yaw, 0.f) : Hero->GetActorRotation();
	Hero->TeleportTo(Spot, Facing, false, true);
	Hero->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	Hero->GetCharacterMovement()->Velocity = Flight;
	AigruliaFx::Burst(GetWorld(), Spot, 60.f, PortalColor, 0.15f);
	Scythe->ReturnToHand();
	Multicast_Play(ThrowAnim, 0.25f, 1.6f);

	if (Enemy)
	{
		// Вириває лезо з ходу
		const AigruliaPlayerState* Player = Hero->GetPlayerState<AigruliaPlayerState>();
		if (igruliaDamage::Hit(Hero->GetAbilitySystemComponent(), Enemy->GetAbilitySystemComponent(),
			Balance.StepDamage * (Player ? Player->GetSkillScale() : 1.f), igruliaTags::DamagePhysical()))
		{
			AddEnergy(Balance.EnergyPerHit);
		}
		Enemy->Stun(Balance.StepStun);
	}
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s PORTAL STEP to %s%s"), *Hero->GetName(), *Spot.ToCompactString(), Enemy ? TEXT(" (enemy)") : TEXT(""));
}

// ----- Поглинуті сили еліт -----

bool UigruliaKaelComponent::CanUsePower(EigruliaAbsorb Power, float Cost, float Cooldown) const
{
	const AigruliaPlayerState* Player = GetHero()->GetPlayerState<AigruliaPlayerState>();
	return Player && GetHero()->GetHero() == EigruliaHero::Kael && GetHero()->CanAct() && Player->HasAbsorbed(Power)
		&& Cooldown <= 0.f && Player->GetAttributeSet()->GetMana() >= Cost;
}

void UigruliaKaelComponent::DarkWave()
{
	if (HasScythe() && CanUsePower(EigruliaAbsorb::DarkWave, UigruliaBalance::Get().WaveCost, WaveCooldownLeft))
	{
		GetHero()->InterruptAttack();
		Server_DarkWave(GetHero()->GetAimPoint());
	}
}

void UigruliaKaelComponent::Server_DarkWave_Implementation(FVector_NetQuantize AimPoint)
{
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	AigruliaCharacter* Hero = GetHero();
	if (!HasScythe() || !CanUsePower(EigruliaAbsorb::DarkWave, Balance.WaveCost, WaveCooldownLeft))
	{
		return;
	}
	AddEnergy(-Balance.WaveCost);
	AddCurse(Balance.CursePerOverload);
	WaveCooldownLeft = Balance.WaveCooldown;
	Hero->SetActorRotation(FRotator(0.f, (AimPoint - Hero->GetActorLocation()).Rotation().Yaw, 0.f));
	Multicast_Play(ThrowAnim, 0.25f, 1.6f);
	AigruliaDarkWave::Launch(Hero, Balance.WaveDamage * Hero->GetPlayerState<AigruliaPlayerState>()->GetSkillScale(), Balance.WaveRange, false);
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s DARK WAVE"), *Hero->GetName());
}

void UigruliaKaelComponent::ShadowDash()
{
	if (CanUsePower(EigruliaAbsorb::Shadow, UigruliaBalance::Get().ShadowDashCost, ShadowCooldownLeft))
	{
		const FVector Wanted = GetHero()->GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
		GetHero()->InterruptAttack();
		Server_ShadowDash(Wanted.IsNearlyZero() ? GetHero()->GetActorForwardVector() : Wanted);
	}
}

void UigruliaKaelComponent::Server_ShadowDash_Implementation(FVector_NetQuantizeNormal Direction)
{
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	AigruliaCharacter* Hero = GetHero();
	const FVector Way = Direction.GetSafeNormal2D();
	if (Way.IsNearlyZero() || !CanUsePower(EigruliaAbsorb::Shadow, Balance.ShadowDashCost, ShadowCooldownLeft))
	{
		return;
	}

	// Вороги не заважають, стіни зупиняють. Під ногами має бути підлога, по якій можна ходити
	const FVector From = Hero->GetActorLocation();
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	float Free = Balance.ShadowDashRange;
	FHitResult Wall;
	if (GetWorld()->SweepSingleByObjectType(Wall, From, From + Way * Free, FQuat::Identity, Static, FCollisionShape::MakeSphere(40.f)))
	{
		Free = FMath::Max(Wall.Distance - 10.f, 0.f);
	}
	FVector Spot;
	bool bFound = false;
	for (; Free > 150.f && !bFound; Free -= 100.f)
	{
		Spot = From + Way * Free;
		FHitResult Floor;
		FNavLocation OnNav;
		bFound = GetWorld()->FindTeleportSpot(Hero, Spot, Hero->GetActorRotation())
			&& !GetWorld()->LineTraceTestByObjectType(From, Spot, Static)
			&& GetWorld()->LineTraceSingleByObjectType(Floor, Spot, Spot - FVector(0.f, 0.f, 3000.f), Static)
			&& (!Nav || Nav->ProjectPointToNavigation(Floor.ImpactPoint, OnNav, FVector(200.f, 200.f, 200.f)));
	}
	if (!bFound)
	{
		Client_Callout(TEXT("no room there"));
		return;
	}

	AddEnergy(-Balance.ShadowDashCost);
	AddCurse(Balance.CursePerThrow);
	ShadowCooldownLeft = Balance.ShadowDashCooldown;
	Hero->MakeInvulnerable(0.25f);
	const FLinearColor Shade(0.3f, 0.05f, 0.9f);
	AigruliaFx::Beam(GetWorld(), From, Spot, Shade, 26.f, 0.3f);
	AigruliaFx::Burst(GetWorld(), Spot, 70.f, Shade, 0.2f);
	const FVector Keep = Hero->GetCharacterMovement()->Velocity;
	Hero->TeleportTo(Spot, Way.Rotation(), false, true);
	Hero->GetCharacterMovement()->Velocity = Keep;

	int32 Hits = 0;
	const float Damage = Balance.ShadowDashDamage * Hero->GetPlayerState<AigruliaPlayerState>()->GetSkillScale();
	for (TActorIterator<AigruliaEnemy> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && FMath::PointDistToSegment(It->GetActorLocation(), From, Spot) < 130.f)
		{
			Hits += igruliaDamage::Hit(Hero->GetAbilitySystemComponent(), It->GetAbilitySystemComponent(), Damage, igruliaTags::DamagePhysical());
		}
	}
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s SHADOW DASH %.0f cm, hits %d"), *Hero->GetName(), FVector::Dist(From, Spot), Hits);
}

// ----- Точні рухи -----

void UigruliaKaelComponent::HandleDodge()
{
	bEvadeRewarded = false;
}

void UigruliaKaelComponent::HandleEvade(const AActor* Attacker)
{
	if (bEvadeRewarded || !Cast<AigruliaEnemy>(Attacker) || GetHero()->GetHero() != EigruliaHero::Kael)
	{
		return;
	}
	bEvadeRewarded = true;
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	AddEnergy(Balance.PerfectEnergy);
	CounterUntil = GetWorld()->GetTimeSeconds() + Balance.CounterTime;
	Client_Callout(TEXT("PERFECT DODGE"));
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s PERFECT DODGE"), *GetOwner()->GetName());
}

void UigruliaKaelComponent::Client_Callout_Implementation(const FString& Text)
{
	Callout = Text;
	CalloutEnds = GetWorld()->GetTimeSeconds() + 0.9;
}

FString UigruliaKaelComponent::GetCallout() const
{
	return GetWorld()->GetTimeSeconds() < CalloutEnds ? Callout : FString();
}

void UigruliaKaelComponent::Multicast_Play_Implementation(UAnimSequence* Sequence, float Start, float Rate)
{
	UAnimInstance* Anim = GetHero()->GetMesh()->GetAnimInstance();
	if (Anim && Sequence && GetHero()->IsAlive())
	{
		Anim->PlaySlotAnimationAsDynamicMontage(Sequence, TEXT("DefaultSlot"), 0.06f, 0.15f, Rate, 1, -1.f, Start);
	}
}
