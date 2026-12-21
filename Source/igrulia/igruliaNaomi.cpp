#include "igruliaNaomi.h"
#include "igrulia.h"
#include "igruliaAttributeSet.h"
#include "igruliaBalance.h"
#include "igruliaCharacter.h"
#include "igruliaDamage.h"
#include "igruliaDarkWave.h"
#include "igruliaEnemyAnim.h"
#include "igruliaFx.h"
#include "igruliaPlayerState.h"
#include "igruliaSpell.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Усі вороги цього героя в радіусі */
	TArray<AActor*> FindFoes(const AActor* Hero, const FVector& Center, float Radius)
	{
		TArray<FOverlapResult> Found;
		Hero->GetWorld()->OverlapMultiByChannel(Found, Center, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Radius));
		const UAbilitySystemComponent* Source = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(const_cast<AActor*>(Hero));
		TArray<AActor*> Result;
		for (const FOverlapResult& Overlap : Found)
		{
			AActor* Other = Overlap.GetActor();
			const UAbilitySystemComponent* Target = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Other);
			if (Target && Other != Hero && !igruliaTags::AreAllies(Source, Target) && !Target->HasMatchingGameplayTag(igruliaTags::StateDead()))
			{
				Result.AddUnique(Other);
			}
		}
		return Result;
	}

	bool HasWallBetween(const UWorld* World, const FVector& From, const FVector& To)
	{
		return World->LineTraceTestByObjectType(From, To, FCollisionObjectQueryParams(ECC_WorldStatic));
	}
}

UigruliaNaomiComponent::UigruliaNaomiComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);

	static ConstructorHelpers::FObjectFinder<UAnimSequence> StaffAnim(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02"));
	StaffMove.Sequence = StaffAnim.Object;
	StaffMove.Damage = 12.f;
	StaffMove.Reach = 200.f;
	StaffMove.HitTime = 0.22f;
	StaffMove.Duration = 0.55f;

	const auto Add = [this](const TCHAR* Name, const TCHAR* Runes, EigruliaSpellKind Kind, const FGameplayTag& Element, EigruliaStatus Status,
		const FLinearColor& Color, float Mana, float Damage, float Radius, float Range, float Speed, float Duration, bool bStaff)
	{
		FigruliaSpell& Spell = Spells.AddDefaulted_GetRef();
		Spell.Name = Name;
		Spell.Runes = Runes;
		Spell.Kind = Kind;
		Spell.Element = Element;
		Spell.Status = Status;
		Spell.Color = Color;
		Spell.Mana = Mana;
		Spell.Damage = Damage;
		Spell.Radius = Radius;
		Spell.Range = Range;
		Spell.Speed = Speed;
		Spell.Duration = Duration;
		Spell.bStaff = bStaff;
	};
	const FLinearColor Fire(1.f, 0.3f, 0.02f);
	const FLinearColor Ice(0.15f, 0.65f, 1.f);
	const FLinearColor Spark(0.75f, 0.65f, 1.f);
	Add(TEXT("Fireball"), TEXT("DRU"), EigruliaSpellKind::Bolt, igruliaTags::ElementFire(), EigruliaStatus::Burn, Fire, 20.f, 25.f, 180.f, 3000.f, 1800.f, 0.f, false);
	Add(TEXT("Ice Spike"), TEXT("DDR"), EigruliaSpellKind::Bolt, igruliaTags::ElementFrost(), EigruliaStatus::Slow, Ice, 12.f, 22.f, 0.f, 3500.f, 3600.f, 0.f, false);
	Add(TEXT("Spark"), TEXT("RRD"), EigruliaSpellKind::Spark, igruliaTags::ElementLightning(), EigruliaStatus::Shock, Spark, 15.f, 20.f, 0.f, 900.f, 0.f, 0.f, false);
	Add(TEXT("Fire Pillar"), TEXT("DRRU"), EigruliaSpellKind::Pillar, igruliaTags::ElementFire(), EigruliaStatus::Burn, Fire, 35.f, 50.f, 260.f, 1800.f, 0.f, 0.7f, true);
	Add(TEXT("Ice Storm"), TEXT("DDLU"), EigruliaSpellKind::Storm, igruliaTags::ElementFrost(), EigruliaStatus::Slow, Ice, 40.f, 4.f, 420.f, 1800.f, 0.f, 5.f, true);
	Add(TEXT("Chain Lightning"), TEXT("RDLU"), EigruliaSpellKind::Chain, igruliaTags::ElementLightning(), EigruliaStatus::Shock, Spark, 35.f, 40.f, 450.f, 1600.f, 0.f, 0.f, true);

	// Поглинуті в еліт: ліва рука, руна темряви
	const FLinearColor Dark(0.45f, 0.08f, 1.f);
	Add(TEXT("Dark Wave"), TEXT("LDRU"), EigruliaSpellKind::Wave, igruliaTags::DamagePhysical(), EigruliaStatus::None, Dark, 30.f, 40.f, 0.f, 1200.f, 0.f, 0.f, true);
	Spells.Last().Needs = EigruliaAbsorb::DarkWave;
	Add(TEXT("Shadow Veil"), TEXT("LUR"), EigruliaSpellKind::Veil, igruliaTags::DamagePhysical(), EigruliaStatus::None, Dark, 35.f, 0.f, 0.f, 2000.f, 0.f, 5.f, true);
	Spells.Last().Needs = EigruliaAbsorb::Shadow;
}

bool UigruliaNaomiComponent::IsKnown(const FigruliaSpell& Spell) const
{
	const AigruliaPlayerState* Player = GetHero()->GetPlayerState<AigruliaPlayerState>();
	return Player && Player->HasAbsorbed(Spell.Needs);
}

void UigruliaNaomiComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UigruliaNaomiComponent, Charged);
}

AigruliaCharacter* UigruliaNaomiComponent::GetHero() const
{
	return Cast<AigruliaCharacter>(GetOwner());
}

// ----- Вигляд: посох і заряджена сфера -----

void UigruliaNaomiComponent::Refresh()
{
	const bool bNaomi = GetHero()->GetHero() == EigruliaHero::Naomi;
	if (bNaomi && !Staff)
	{
		USkeletalMeshComponent* Model = GetHero()->GetMesh();
		const auto MakePart = [&](const TCHAR* Shape, const TCHAR* Material, const FTransform& Offset)
		{
			UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner());
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Shape));
			Part->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, Material));
			Part->SetupAttachment(Model, TEXT("hand_r"));
			Part->SetRelativeTransform(Offset * UigruliaEnemyAnim::GetGripFrame(Model, true));
			Part->RegisterComponent();
			return Part;
		};
		Staff = MakePart(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), TEXT("/Game/LevelPrototyping/Materials/M_FlatCol.M_FlatCol"),
			FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, 10.f), FVector(0.045f, 0.045f, 1.7f)));
		if (UMaterialInstanceDynamic* Wood = Staff->CreateDynamicMaterialInstance(0))
		{
			Wood->SetVectorParameterValue(TEXT("Base Color"), FLinearColor(0.1f, 0.05f, 0.025f));
		}
		Orb = MakePart(TEXT("/Engine/BasicShapes/Sphere.Sphere"), TEXT("/Game/Enemies/M_EnemyGlow.M_EnemyGlow"),
			FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, 108.f), FVector(0.3f)));
		Orb->SetCastShadow(false);
		OrbMaterial = Orb->CreateDynamicMaterialInstance(0);
	}
	if (Staff)
	{
		Staff->SetVisibility(bNaomi);
	}
	if (!bNaomi && GetOwner()->HasAuthority())
	{
		Charged = INDEX_NONE;
	}
	OnRep_Charged();
}

void UigruliaNaomiComponent::OnRep_Charged()
{
	const FigruliaSpell* Spell = GetCharged();
	if (Orb)
	{
		Orb->SetVisibility(Spell != nullptr);
	}
	if (OrbMaterial && Spell)
	{
		OrbMaterial->SetVectorParameterValue(TEXT("Color"), Spell->Color * 4.f);
	}
}

// ----- Введення -----

void UigruliaNaomiComponent::SetEntering(bool bHeld)
{
	bHeld = bHeld && GetHero()->CanAct() && GetHero()->GetHero() == EigruliaHero::Naomi;
	if (bEntering != bHeld)
	{
		bEntering = bHeld;
		Typed.Reset();
	}
}

void UigruliaNaomiComponent::AddRune(TCHAR Rune)
{
	if (!bEntering || MistakeLeft > 0.f)
	{
		return;
	}
	IdleTime = 0.f;
	Typed.AppendChar(Rune);
	bool bPossible = false;
	for (int32 i = 0; i < Spells.Num(); ++i)
	{
		if (!IsKnown(Spells[i]))
		{
			continue;
		}
		if (Spells[i].Runes == Typed)
		{
			const AigruliaPlayerState* Player = GetHero()->GetPlayerState<AigruliaPlayerState>();
			Typed.Reset();
			if (!Player || Player->GetAttributeSet()->GetMana() < Spells[i].Mana)
			{
				MistakeLeft = UigruliaBalance::Get().CastMistakePause;
				return;
			}
			Charged = i; // сферу видно одразу, сервер підтвердить
			OnRep_Charged();
			Server_Charge(i);
			return;
		}
		bPossible |= Spells[i].Runes.StartsWith(Typed);
	}
	if (!bPossible)
	{
		Typed.Reset();
		MistakeLeft = UigruliaBalance::Get().CastMistakePause;
	}
}

void UigruliaNaomiComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	MistakeLeft = FMath::Max(MistakeLeft - DeltaTime, 0.f);
	IdleTime += DeltaTime;
	if (!Typed.IsEmpty() && IdleTime > UigruliaBalance::Get().CastTimeout)
	{
		Typed.Reset();
	}

	if (GetOwner()->HasAuthority() && GetHero()->GetHero() == EigruliaHero::Naomi)
	{
		const AigruliaPlayerState* Player = GetHero()->GetPlayerState<AigruliaPlayerState>();
		UAbilitySystemComponent* ASC = GetHero()->GetAbilitySystemComponent();
		if (Player && ASC && Player->GetAttributeSet()->GetMana() < Player->GetAttributeSet()->GetMaxMana())
		{
			ASC->SetNumericAttributeBase(UigruliaAttributeSet::GetManaAttribute(),
				Player->GetAttributeSet()->GetMana() + UigruliaBalance::Get().ManaRegen * Player->GetResourceScale() * DeltaTime);
		}
		if (Charged != INDEX_NONE && !GetHero()->IsAlive())
		{
			Charged = INDEX_NONE;
			OnRep_Charged();
		}
	}
}

void UigruliaNaomiComponent::Server_Charge_Implementation(int32 Index)
{
	const AigruliaPlayerState* Player = GetHero()->GetPlayerState<AigruliaPlayerState>();
	if (!Spells.IsValidIndex(Index) || !IsKnown(Spells[Index]) || !Player || !GetHero()->CanAct() || Player->GetHero() != EigruliaHero::Naomi
		|| Player->GetAttributeSet()->GetMana() < Spells[Index].Mana)
	{
		Client_Rejected();
		return;
	}
	Charged = Index;
	OnRep_Charged();
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s charges %s"), *GetOwner()->GetName(), *Spells[Index].Name);
}

void UigruliaNaomiComponent::Client_Rejected_Implementation()
{
	Charged = INDEX_NONE;
	OnRep_Charged();
}

bool UigruliaNaomiComponent::Release()
{
	if (!GetCharged())
	{
		return false;
	}
	if (GetHero()->CanAct())
	{
		Server_Release(GetHero()->GetAimPoint());
		Charged = INDEX_NONE;
		OnRep_Charged();
	}
	return true;
}

void UigruliaNaomiComponent::Cancel()
{
	Typed.Reset();
	if (GetCharged())
	{
		Charged = INDEX_NONE;
		OnRep_Charged();
		Server_Cancel();
	}
}

void UigruliaNaomiComponent::Server_Cancel_Implementation()
{
	Charged = INDEX_NONE;
	OnRep_Charged();
}

void UigruliaNaomiComponent::Server_Release_Implementation(FVector_NetQuantize AimPoint)
{
	const FigruliaSpell* Spell = GetCharged();
	UAbilitySystemComponent* ASC = GetHero()->GetAbilitySystemComponent();
	const AigruliaPlayerState* Player = GetHero()->GetPlayerState<AigruliaPlayerState>();
	if (Spell && ASC && Player && GetHero()->CanAct() && Player->GetAttributeSet()->GetMana() >= Spell->Mana)
	{
		// Мана витрачається, коли заклинання вилетіло, а не коли заряджене
		ASC->SetNumericAttributeBase(UigruliaAttributeSet::GetManaAttribute(), Player->GetAttributeSet()->GetMana() - Spell->Mana);
		CastSpell(*Spell, AimPoint);
	}
	Charged = INDEX_NONE;
	OnRep_Charged();
}

// ----- Заклинання (сервер) -----

void UigruliaNaomiComponent::CastSpell(const FigruliaSpell& Spell, const FVector& AimPoint)
{
	AigruliaCharacter* Hero = GetHero();
	const FVector From = Hero->GetActorLocation() + FVector(0.f, 0.f, 45.f);
	FVector Direction = (AimPoint - From).GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		Direction = Hero->GetActorForwardVector();
	}
	const float Damage = Spell.Damage * Hero->GetPlayerState<AigruliaPlayerState>()->GetSkillScale();
	Hero->SetActorRotation(FRotator(0.f, Direction.Rotation().Yaw, 0.f));
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s casts %s"), *Hero->GetName(), *Spell.Name);

	switch (Spell.Kind)
	{
	case EigruliaSpellKind::Bolt:
		AigruliaSpellBolt::Launch(Hero, From + Direction * 60.f, Direction, Spell, Damage);
		break;

	case EigruliaSpellKind::Spark:
		CastSpark(Spell, From, Direction, Damage);
		break;

	case EigruliaSpellKind::Chain:
		CastChain(Spell, From, Direction, Damage);
		break;

	case EigruliaSpellKind::Wave:
		AigruliaDarkWave::Launch(Hero, Damage, Spell.Range, true);
		break;

	case EigruliaSpellKind::Veil:
		CastVeil(Spell, From, Direction);
		break;

	case EigruliaSpellKind::Pillar:
	case EigruliaSpellKind::Storm:
	{
		// Місце під прицілом, не далі за Range, на підлозі
		FVector Point = From + (AimPoint - From).GetClampedToMaxSize(Spell.Range);
		FHitResult Floor;
		Point += FVector(0.f, 0.f, 60.f);
		if (GetWorld()->LineTraceSingleByObjectType(Floor, Point, Point - FVector(0.f, 0.f, 2000.f), FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			Point = Floor.ImpactPoint;
		}
		AigruliaSpellZone::Launch(Hero, Point, Spell, Damage);
		break;
	}
	}
}

AActor* UigruliaNaomiComponent::FindTarget(const FVector& From, const FVector& Direction, float Range, float HalfAngle) const
{
	// Найближча до прицілу ціль, а не найближча до героя
	AActor* Best = nullptr;
	float BestDot = FMath::Cos(FMath::DegreesToRadians(HalfAngle));
	for (AActor* Foe : FindFoes(GetOwner(), From, Range))
	{
		const float Dot = FVector::DotProduct(Direction, (Foe->GetActorLocation() - From).GetSafeNormal());
		if (Dot > BestDot && !HasWallBetween(GetWorld(), From, Foe->GetActorLocation()))
		{
			BestDot = Dot;
			Best = Foe;
		}
	}
	return Best;
}

void UigruliaNaomiComponent::CastSpark(const FigruliaSpell& Spell, const FVector& From, const FVector& Direction, float Damage)
{
	AActor* Target = FindTarget(From, Direction, Spell.Range, 35.f);
	AigruliaFx::Beam(GetWorld(), From, Target ? Target->GetActorLocation() : From + Direction * Spell.Range * 0.6f, Spell.Color, 10.f);
	if (Target)
	{
		igruliaDamage::Hit(GetHero()->GetAbilitySystemComponent(), UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target), Damage, Spell.Element, Spell.Status);
	}
}

void UigruliaNaomiComponent::CastVeil(const FigruliaSpell& Spell, const FVector& From, const FVector& Direction)
{
	AigruliaCharacter* Best = GetHero();
	float BestDot = FMath::Cos(FMath::DegreesToRadians(30.f));
	for (TActorIterator<AigruliaCharacter> It(GetWorld()); It; ++It)
	{
		const FVector To = It->GetActorLocation() - From;
		if (*It != GetHero() && It->IsAlive() && To.Size() < Spell.Range && !HasWallBetween(GetWorld(), From, It->GetActorLocation())
			&& FVector::DotProduct(Direction, To.GetSafeNormal()) > BestDot)
		{
			BestDot = FVector::DotProduct(Direction, To.GetSafeNormal());
			Best = *It;
		}
	}
	if (Best != GetHero())
	{
		AigruliaFx::Beam(GetWorld(), From, Best->GetActorLocation(), Spell.Color, 10.f);
	}
	AigruliaFx::Burst(GetWorld(), Best->GetActorLocation(), 110.f, Spell.Color, 0.35f);
	Best->SetVeil(Spell.Duration);
}

void UigruliaNaomiComponent::CastChain(const FigruliaSpell& Spell, const FVector& From, const FVector& Direction, float Damage)
{
	AActor* Target = FindTarget(From, Direction, Spell.Range, 20.f);
	if (!Target)
	{
		AigruliaFx::Beam(GetWorld(), From, From + Direction * Spell.Range * 0.5f, Spell.Color, 14.f);
		return;
	}
	// Одну ціль двічі не б'є, по своїх не перескакує
	TArray<AActor*> Struck;
	FVector Start = From;
	for (const float Share : { 1.f, 0.6f, 0.35f })
	{
		const FVector End = Target->GetActorLocation();
		AigruliaFx::Beam(GetWorld(), Start, End, Spell.Color, 14.f);
		Struck.Add(Target);
		igruliaDamage::Hit(GetHero()->GetAbilitySystemComponent(), UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target), Damage * Share, Spell.Element, Spell.Status);

		AActor* Next = nullptr;
		float NextDist = Spell.Radius;
		for (AActor* Foe : FindFoes(GetOwner(), End, Spell.Radius + 50.f))
		{
			const float Dist = FVector::Dist(Foe->GetActorLocation(), End);
			if (!Struck.Contains(Foe) && Dist < NextDist && !HasWallBetween(GetWorld(), End, Foe->GetActorLocation()))
			{
				NextDist = Dist;
				Next = Foe;
			}
		}
		if (!Next)
		{
			break;
		}
		Start = End;
		Target = Next;
	}
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] chain lightning struck %d"), Struck.Num());
}
