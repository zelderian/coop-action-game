#include "igruliaEnemy.h"
#include "igrulia.h"
#include "igruliaTags.h"
#include "igruliaAttributeSet.h"
#include "igruliaCharacter.h"
#include "igruliaGE_Damage.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

namespace
{
	const FName ColorParam(TEXT("Color"));
	const FLinearColor IdleColor(0.25f, 0.25f, 0.3f);
	const FLinearColor WindupColor(1.f, 0.25f, 0.f);
	const FLinearColor StrikeColor(1.f, 0.9f, 0.6f);
}

AigruliaEnemy::AigruliaEnemy()
{
	PrimaryActorTick.bCanEverTick = true;

	// ШІ: контролер з'являється сам (і для розставлених на рівні, і для заспавнених). Існує тільки на сервері
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	// Тимчасове тіло й меч зі стандартних фігур рушія
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(GetCapsuleComponent());
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyMesh->SetRelativeScale3D(FVector(0.8f, 0.8f, 1.9f));
	if (CylinderMesh.Succeeded())
	{
		BodyMesh->SetStaticMesh(CylinderMesh.Object);
	}

	SwordPivot = CreateDefaultSubobject<USceneComponent>(TEXT("SwordPivot"));
	SwordPivot->SetupAttachment(GetCapsuleComponent());
	SwordPivot->SetRelativeLocation(FVector(10.f, 55.f, 10.f));

	SwordMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SwordMesh"));
	SwordMesh->SetupAttachment(SwordPivot);
	SwordMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SwordMesh->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	SwordMesh->SetRelativeScale3D(FVector(0.08f, 0.15f, 1.2f));
	if (CubeMesh.Succeeded())
	{
		SwordMesh->SetStaticMesh(CubeMesh.Object);
	}

	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	AttributeSet = CreateDefaultSubobject<UigruliaAttributeSet>(TEXT("AttributeSet"));
}

UAbilitySystemComponent* AigruliaEnemy::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AigruliaEnemy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AigruliaEnemy, bDead);
	DOREPLIFETIME(AigruliaEnemy, AttackPhase);
}

void AigruliaEnemy::BeginPlay()
{
	Super::BeginPlay();

	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	BodyMaterial = BodyMesh->CreateDynamicMaterialInstance(0);
	UpdateAttackVisuals();

	AbilitySystemComponent->InitAbilityActorInfo(this, this);

	if (HasAuthority())
	{
		AbilitySystemComponent->AddLooseGameplayTag(igruliaTags::TeamEnemy());
		AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetMaxHealthAttribute(), MaxHealth);
		AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetHealthAttribute(), MaxHealth);
		AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(
			UigruliaAttributeSet::GetHealthAttribute()).AddUObject(this, &AigruliaEnemy::OnHealthChanged);
	}
}

void AigruliaEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

#if ENABLE_DRAW_DEBUG
	// Тимчасовий підпис HP над головою
	if (!bDead && AttributeSet && GetNetMode() != NM_DedicatedServer)
	{
		DrawDebugString(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 130.f),
			FString::Printf(TEXT("HP %.0f"), AttributeSet->GetHealth()), nullptr, FColor::White, 0.f, true);
	}
#endif

	// ----- Далі тільки сервер -----
	if (!HasAuthority() || bDead)
	{
		return;
	}

	CooldownRemaining -= DeltaSeconds;

	// Ціль переглядаємо кілька разів на секунду, а не щокадру
	RetargetTimer -= DeltaSeconds;
	if (RetargetTimer <= 0.f && AttackPhase == EigruliaAttackPhase::Idle)
	{
		RetargetTimer = 0.3f;
		Target = FindTarget();

		if (AAIController* AI = Cast<AAIController>(GetController()))
		{
			if (Target)
			{
				AI->MoveToActor(Target, AttackRange * 0.6f);
			}
			else
			{
				AI->StopMovement();
			}
		}
	}

	switch (AttackPhase)
	{
	case EigruliaAttackPhase::Idle:
		if (Target && CooldownRemaining <= 0.f
			&& FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) <= AttackRange)
		{
			if (AAIController* AI = Cast<AAIController>(GetController()))
			{
				AI->StopMovement();
			}
			SetAttackPhase(EigruliaAttackPhase::Windup, WindupTime);
		}
		break;

	case EigruliaAttackPhase::Windup:
		FaceTarget(DeltaSeconds);
		PhaseTimeRemaining -= DeltaSeconds;
		if (PhaseTimeRemaining <= 0.f)
		{
			DoStrike();
			SetAttackPhase(EigruliaAttackPhase::Strike, 0.25f);
		}
		break;

	case EigruliaAttackPhase::Strike:
		PhaseTimeRemaining -= DeltaSeconds;
		if (PhaseTimeRemaining <= 0.f)
		{
			CooldownRemaining = AttackCooldown;
			SetAttackPhase(EigruliaAttackPhase::Idle, 0.f);
		}
		break;
	}
}

APawn* AigruliaEnemy::FindTarget() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (!GameState)
	{
		return nullptr;
	}

	// Спершу найближчий живий гравець, якщо таких немає, то гравець у нокауті (добити)
	APawn* BestAlive = nullptr;
	APawn* BestDowned = nullptr;
	float BestAliveDist = TNumericLimits<float>::Max();
	float BestDownedDist = TNumericLimits<float>::Max();

	for (APlayerState* OtherState : GameState->PlayerArray)
	{
		AigruliaCharacter* Player = OtherState ? OtherState->GetPawn<AigruliaCharacter>() : nullptr;
		if (!Player)
		{
			continue;
		}

		const float Dist = FVector::DistSquared(GetActorLocation(), Player->GetActorLocation());
		if (Player->IsAlive() && Dist < BestAliveDist)
		{
			BestAliveDist = Dist;
			BestAlive = Player;
		}
		else if (Player->IsDowned() && Dist < BestDownedDist)
		{
			BestDownedDist = Dist;
			BestDowned = Player;
		}
	}
	return BestAlive ? BestAlive : BestDowned;
}

void AigruliaEnemy::SetAttackPhase(EigruliaAttackPhase NewPhase, float Duration)
{
	AttackPhase = NewPhase;
	PhaseTimeRemaining = Duration;
	UpdateAttackVisuals(); // на сервері OnRep не викликається сам
}

void AigruliaEnemy::FaceTarget(float DeltaSeconds)
{
	if (!Target)
	{
		return;
	}
	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	const FRotator Wanted(0.f, ToTarget.Rotation().Yaw, 0.f);
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Wanted, DeltaSeconds, 8.f));
}

void AigruliaEnemy::DoStrike()
{
	const FVector Center = GetActorLocation() + GetActorForwardVector() * (AttackRange * 0.6f);

#if ENABLE_DRAW_DEBUG
	DrawDebugSphere(GetWorld(), Center, AttackRadius, 12, FColor::Orange, false, 0.4f);
#endif

	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyStrike), false, this);
	GetWorld()->SweepMultiByChannel(Hits, Center, Center + FVector(0.f, 0.f, 1.f), FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeSphere(AttackRadius), Params);

	TSet<AActor*> Processed;
	for (const FHitResult& Hit : Hits)
	{
		AActor* Victim = Hit.GetActor();
		if (!Victim || Processed.Contains(Victim))
		{
			continue;
		}
		Processed.Add(Victim);

		UAbilitySystemComponent* VictimASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Victim);
		if (!VictimASC || VictimASC->HasMatchingGameplayTag(igruliaTags::StateDead())
			|| igruliaTags::AreAllies(AbilitySystemComponent, VictimASC))
		{
			continue;
		}

		// Той самий шлях шкоди, що й у гравців
		FGameplayEffectContextHandle Context = AbilitySystemComponent->MakeEffectContext();
		FGameplayEffectSpecHandle Spec = AbilitySystemComponent->MakeOutgoingSpec(UigruliaGE_Damage::StaticClass(), 1.f, Context);
		if (Spec.IsValid())
		{
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s hits %s for %.0f"), *GetName(), *Victim->GetName(), AttackDamage);
			Spec.Data->SetSetByCallerMagnitude(igruliaTags::DataDamage(), -AttackDamage);
			AbilitySystemComponent->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), VictimASC);
		}
	}
}

void AigruliaEnemy::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s Health %.0f -> %.0f"), *GetName(), Data.OldValue, Data.NewValue);
	if (Data.NewValue <= 0.f)
	{
		Die();
	}
}

void AigruliaEnemy::Die()
{
	if (bDead)
	{
		return;
	}

	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s DIED"), *GetName());
	bDead = true;
	Target = nullptr;
	AbilitySystemComponent->AddLooseGameplayTag(igruliaTags::StateDead());

	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
	}

	SetAttackPhase(EigruliaAttackPhase::Idle, 0.f);
	OnRep_Dead();

	// Пізніше тут випадатиме зброя (пункт 2.4)
	SetLifeSpan(CorpseLifeSpan);
}

void AigruliaEnemy::OnRep_Dead()
{
	if (!bDead)
	{
		return;
	}

	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Тимчасова «смерть»: тіло падає на бік і темніє
	BodyMesh->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
	BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -70.f));
	SwordPivot->SetVisibility(false, true);
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(ColorParam, FLinearColor(0.05f, 0.05f, 0.05f));
	}
}

void AigruliaEnemy::OnRep_AttackPhase()
{
	UpdateAttackVisuals();
}

void AigruliaEnemy::UpdateAttackVisuals()
{
	if (bDead)
	{
		return;
	}

	FLinearColor Color = IdleColor;
	FRotator SwordRotation = FRotator(-20.f, 0.f, 0.f);

	switch (AttackPhase)
	{
	case EigruliaAttackPhase::Windup:
		// Телеграф: помаранчеве світіння і меч занесений назад
		Color = WindupColor;
		SwordRotation = FRotator(45.f, 0.f, 0.f);
		break;
	case EigruliaAttackPhase::Strike:
		Color = StrikeColor;
		SwordRotation = FRotator(-100.f, 0.f, 0.f);
		break;
	default:
		break;
	}

	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(ColorParam, Color);
	}
	SwordPivot->SetRelativeRotation(SwordRotation);
}
