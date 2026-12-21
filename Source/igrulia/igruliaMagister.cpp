#include "igruliaMagister.h"
#include "igrulia.h"
#include "igruliaArena.h"
#include "igruliaAttributeSet.h"
#include "igruliaBalance.h"
#include "igruliaCharacter.h"
#include "igruliaFx.h"
#include "igruliaLantern.h"
#include "AbilitySystemComponent.h"
#include "Components/LightComponentBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FLinearColor DarknessColor(1.1f, 0.15f, 2.6f);
	const FLinearColor PullColor(0.5f, 0.1f, 1.2f);
}

AigruliaMagister::AigruliaMagister(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bAlwaysRelevant = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Flat(TEXT("/Game/LevelPrototyping/Materials/M_FlatCol.M_FlatCol"));
	for (int32 i = 0; i < 6; ++i)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Plate%d"), i));
		Part->SetupAttachment(GetMesh());
		Part->SetStaticMesh(Cube.Object);
		Part->SetMaterial(0, Flat.Object);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetVisibility(false);
		PlateMeshes.Add(Part);
	}
}

void AigruliaMagister::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AigruliaMagister, Stage);
	DOREPLIFETIME(AigruliaMagister, Plates);
}

void AigruliaMagister::BeginPlay()
{
	Super::BeginPlay();
	const FName Bones[] = { TEXT("spine_04"), TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("pelvis"), TEXT("thigh_l"), TEXT("thigh_r") };
	const FVector Sizes[] = { FVector(0.5f, 0.42f, 0.5f), FVector(0.34f, 0.26f, 0.26f), FVector(0.34f, 0.26f, 0.26f),
		FVector(0.4f, 0.44f, 0.26f), FVector(0.4f, 0.22f, 0.24f), FVector(0.4f, 0.22f, 0.24f) };
	for (int32 i = 0; i < PlateMeshes.Num(); ++i)
	{
		PlateMeshes[i]->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, Bones[i]);
		PlateMeshes[i]->SetRelativeTransform(FTransform(FRotator(8.f * i, 5.f * i, 0.f), FVector::ZeroVector, Sizes[i]));
		if (UMaterialInstanceDynamic* Steel = PlateMeshes[i]->CreateDynamicMaterialInstance(0))
		{
			Steel->SetVectorParameterValue(TEXT("Base Color"), FLinearColor(0.16f, 0.15f, 0.17f) * (1.f + 0.25f * (i % 3)));
		}
	}
	UpdateVisuals();
}

void AigruliaMagister::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (EndPlayReason == EEndPlayReason::Destroyed)
	{
		SetHallDark(false);
	}
	Super::EndPlay(EndPlayReason);
}

// ----- Репліки -----

void AigruliaMagister::Multicast_Say_Implementation(const FString& Text)
{
	Line = Text;
	LineEnds = GetWorld()->GetTimeSeconds() + 5.0;
}

FString AigruliaMagister::GetLine() const
{
	return GetWorld()->GetTimeSeconds() < LineEnds ? Line : FString();
}

// ----- Вигляд -----

void AigruliaMagister::OnRep_Stage()
{
	if (HasActorBegunPlay())
	{
		UpdateVisuals();
	}
}

FLinearColor AigruliaMagister::GetRestColor() const
{
	return Stage == EigruliaMagisterStage::Darkness ? DarknessColor : GetData()->BodyColor;
}

void AigruliaMagister::UpdateVisuals()
{
	Super::UpdateVisuals();
	for (int32 i = 0; i < PlateMeshes.Num(); ++i)
	{
		PlateMeshes[i]->SetVisibility(i < Plates && !IsDead());
	}
	SetHallDark(Stage == EigruliaMagisterStage::Darkness && !IsDead());
}

void AigruliaMagister::SetHallDark(bool bDark)
{
	if (bHallDark == bDark)
	{
		return;
	}
	bHallDark = bDark;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("HallLight")))
		{
			It->ForEachComponent<ULightComponentBase>(false, [bDark](ULightComponentBase* Light) { Light->SetVisibility(!bDark); });
		}
	}
}

bool AigruliaMagister::IsExposed() const
{
	return Stage != EigruliaMagisterStage::Darkness || AigruliaLantern::IsLit(GetWorld(), GetActorLocation());
}

// ----- Бій (сервер) -----

void AigruliaMagister::Engage()
{
	bEngaged = true;
	PlayerCount = 0;
	for (TActorIterator<AigruliaCharacter> It(GetWorld()); It; ++It)
	{
		PlayerCount += It->IsAlive();
		bMarkSeen |= It->GetHero() == EigruliaHero::Kael;
	}
	PlayerCount = FMath::Max(PlayerCount, 1);
	const float Lost = AttributeSet->GetMaxHealth() - AttributeSet->GetHealth();
	const float Whole = GetData()->MaxHealth * (1.f + HealthPerPlayer * (PlayerCount - 1));
	AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetMaxHealthAttribute(), Whole);
	AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetHealthAttribute(), FMath::Max(Whole - Lost, 1.f));
	CooldownRemaining = 2.5f; // спершу говорить
	Multicast_Say(bMarkSeen ? TEXT("I know that mark. So your master has sent you for the debt.") : TEXT("The living do not come here. Did he send you for the debt?"));
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] MAGISTER engages %d players, HP %.0f"), PlayerCount, Whole);
}

void AigruliaMagister::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || !CanFight() || !IsAlerted())
	{
		return;
	}
	if (!bEngaged)
	{
		Engage();
	}

	const float Whole = AttributeSet->GetMaxHealth();
	if (Act == EAct::None)
	{
		if (Stage == EigruliaMagisterStage::Knight && AttributeSet->GetHealth() <= Whole * CollectorHealth)
		{
			EnterStage(EigruliaMagisterStage::Collector);
			return;
		}
		if (Stage == EigruliaMagisterStage::Collector && AttributeSet->GetHealth() <= Whole * DarknessHealth)
		{
			EnterStage(EigruliaMagisterStage::Darkness);
			return;
		}
	}

	const bool bFree = Act == EAct::None && AttackPhase == EigruliaAttackPhase::Idle && GetCharacterMovement()->IsMovingOnGround();
	if (Stage == EigruliaMagisterStage::Collector && Plates == 0)
	{
		PullTimer -= DeltaSeconds;
		if (PullTimer <= 0.f && bFree)
		{
			BeginPull();
		}
	}
	else if (Stage == EigruliaMagisterStage::Darkness)
	{
		LitTime = FMath::Max(LitTime + (IsExposed() ? DeltaSeconds : -DeltaSeconds), 0.f);
		if (LitTime > LightPatience && bFree)
		{
			LitTime = 0.f;
			FigruliaFxData Ring;
			Ring.Shape = EigruliaFxShape::Ring;
			Ring.Size = GustRadius;
			Ring.Color = PullColor;
			Ring.Life = 1.4f;
			Ring.bSteady = true;
			AigruliaFx::Spawn(GetWorld(), GetNavAgentLocation() + FVector(0.f, 0.f, 4.f), Ring);
			Begin(EAct::Gust, 1.4f);
		}
	}
}

void AigruliaMagister::Begin(EAct NewAct, float Duration)
{
	StopMoving();
	ResetAction(0.f);
	Act = NewAct;
	SetAttackPhase(EigruliaAttackPhase::Special, Duration);
}

void AigruliaMagister::EnterStage(EigruliaMagisterStage NewStage)
{
	// Сильний удар не перестрибує через фазу
	Plates = 0;
	Parries = 0;
	Stage = NewStage;
	AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetHealthAttribute(),
		AttributeSet->GetMaxHealth() * (NewStage == EigruliaMagisterStage::Collector ? CollectorHealth : DarknessHealth));
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] MAGISTER stage %d"), static_cast<int32>(Stage));
	if (NewStage == EigruliaMagisterStage::Collector)
	{
		Multicast_Say(TEXT("My brothers gave me their lives. They will lend me their armour."));
		BeginPull();
	}
	else
	{
		Multicast_Say(TEXT("I let the dark in so they would not die. See what is left of us."));
		AigruliaFx::Burst(GetWorld(), GetActorLocation(), 350.f, PullColor, 0.6f);
		if (!AigruliaLantern::Find(GetWorld()))
		{
			// Лампада ордену загоряється посеред залу, коли гасне все інше
			GetWorld()->SpawnActor<AigruliaLantern>(Home - FVector(0.f, 0.f, GetSimpleCollisionHalfHeight()), FRotator::ZeroRotator);
		}
		Begin(EAct::Fall, 3.f);
	}
	OnRep_Stage();
}

void AigruliaMagister::BeginPull()
{
	TArray<AigruliaArmorPile*> Piles;
	for (TActorIterator<AigruliaArmorPile> It(GetWorld()); It; ++It)
	{
		if (!It->IsBroken())
		{
			Piles.Add(*It);
		}
	}
	PullTimer = PullCooldown;
	if (Piles.IsEmpty())
	{
		return;
	}
	Piles.Sort([this](const AigruliaArmorPile& A, const AigruliaArmorPile& B) { return GetDistanceTo(&A) < GetDistanceTo(&B); });
	Piles.SetNum(FMath::Min(Piles.Num(), 2));
	Pulled.Reset();
	for (AigruliaArmorPile* Pile : Piles)
	{
		Pulled.Add(Pile);
		Pile->ShowPull(GetActorLocation(), PullTime);
	}
	Begin(EAct::Pull, PullTime);
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] MAGISTER pulls %d piles"), Pulled.Num());
}

void AigruliaMagister::EndSpecial()
{
	const EAct Done = Act;
	Act = EAct::None;
	ResetAction(0.6f);
	if (Done == EAct::Pull)
	{
		for (const TWeakObjectPtr<AigruliaArmorPile>& Pile : Pulled)
		{
			if (Pile.IsValid() && !Pile->IsBroken())
			{
				Plates = FMath::Min(Plates + PlatesPerPile, PlateMeshes.Num());
				Pile->Destroy();
			}
		}
		Pulled.Reset();
		PlateDamage = 0.f;
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] MAGISTER wears %d plates"), Plates);
		if (Plates == 0)
		{
			ForceStun(3.f); // купи розбили в нього на очах
		}
		OnRep_Stage();
	}
	else if (Done == EAct::Gust)
	{
		BlowLanternAway();
	}
}

void AigruliaMagister::BlowLanternAway()
{
	const FVector Feet = GetNavAgentLocation();
	AigruliaFx::Burst(GetWorld(), GetActorLocation(), GustRadius, PullColor, 0.4f);
	for (TActorIterator<AigruliaCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsAlive() && FVector::Dist2D(It->GetActorLocation(), Feet) < GustRadius)
		{
			It->LaunchCharacter((It->GetActorLocation() - Feet).GetSafeNormal2D() * 750.f + FVector(0.f, 0.f, 250.f), true, true);
		}
	}
	AigruliaLantern* Lantern = AigruliaLantern::Find(GetWorld());
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Lantern || !Nav || FVector::Dist2D(Lantern->GetActorLocation(), Feet) > UigruliaBalance::Get().LanternRadius)
	{
		return;
	}
	for (int32 Try = 0; Try < 30; ++Try)
	{
		const FVector Wanted = Home + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * FMath::FRandRange(300.f, 1400.f);
		FNavLocation Spot;
		if (FVector::Dist2D(Wanted, Feet) > 900.f && Nav->ProjectPointToNavigation(Wanted, Spot, FVector(100.f, 100.f, 300.f)))
		{
			Lantern->MoveTo(Spot.Location);
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] MAGISTER blows the lantern to %s"), *Spot.Location.ToCompactString());
			break;
		}
	}
}

bool AigruliaMagister::IsAttackAllowed(const FigruliaEnemyAttack& Attack) const
{
	return Attack.Stages == 0 || (Attack.Stages & (1 << static_cast<int32>(Stage))) != 0;
}

float AigruliaMagister::GetIncomingDamageScale(const FGameplayTagContainer& Types, const UAbilitySystemComponent* Attacker)
{
	const float Scale = Super::GetIncomingDamageScale(Types, Attacker);
	if (Act == EAct::Fall || !IsExposed())
	{
		return 0.f;
	}
	return Plates > 0 ? Scale * PlatedDamage : Scale;
}

void AigruliaMagister::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	Super::OnHealthChanged(Data);
	if (Plates <= 0 || Data.NewValue >= Data.OldValue || !CanFight())
	{
		return;
	}
	// Удари збивають пластини одну за одною
	const float Toughness = PlateHealth * (1.f + HealthPerPlayer * (PlayerCount - 1));
	PlateDamage += (Data.OldValue - Data.NewValue) / PlatedDamage;
	while (PlateDamage >= Toughness && Plates > 0)
	{
		PlateDamage -= Toughness;
		--Plates;
		AigruliaFx::Burst(GetWorld(), GetActorLocation() + FMath::VRand() * 50.f, 60.f, FLinearColor(1.f, 0.7f, 0.3f), 0.25f);
		if (Plates == 0)
		{
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] MAGISTER armour knocked off"));
			PullTimer = PullCooldown;
			ForceStun(3.f);
		}
	}
	OnRep_Stage();
}

void AigruliaMagister::HandleParried()
{
	if (Act != EAct::None || !CanFight())
	{
		return;
	}
	// Одне відбиття збиває удар, друге відкриває його надовго
	const bool bOpen = ++Parries >= 2;
	if (bOpen)
	{
		Parries = 0;
	}
	ForceStun(bOpen ? 2.5f : 0.8f);
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] MAGISTER parried%s"), bOpen ? TEXT(", OPEN") : TEXT(""));
}

void AigruliaMagister::Die()
{
	if (Stage != EigruliaMagisterStage::Darkness || Act == EAct::Fall)
	{
		return; // Tick поверне HP до межі фази
	}
	Multicast_Say(bMarkSeen ? TEXT("You are not his envoy... Then he will come for you as well.") : TEXT("It is quiet. At last, it is quiet."));
	Super::Die();
	SetLifeSpan(8.f); // репліку ще читають
}
