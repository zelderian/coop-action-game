#include "igruliaEnemy.h"
#include "igrulia.h"
#include "igruliaTags.h"
#include "igruliaAttributeSet.h"
#include "igruliaCharacter.h"
#include "igruliaEnemyData.h"
#include "igruliaEnemyAnim.h"
#include "igruliaDamage.h"
#include "igruliaArrow.h"
#include "igruliaDarkWave.h"
#include "igruliaGameMode.h"
#include "igruliaPlayerState.h"
#include "igruliaMovementComponent.h"
#include "igruliaNavigation.h"
#include "NavigationSystem.h"
#include "igruliaSquadSubsystem.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "AnimationRuntime.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "igruliaFx.h"
#include "igruliaLantern.h"
#include "igruliaBalance.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"

namespace
{
	const FName ColorParam(TEXT("Base Color"));
	const FLinearColor ShieldColor(0.12f, 0.16f, 0.25f);
	const FLinearColor SignalColor(1.f, 0.8f, 0.f);
	const FLinearColor CoreColor(0.5f, 0.05f, 1.f);
	const FLinearColor RecoverColor(0.1f, 0.2f, 0.45f);
	const FLinearColor WindupColor(1.f, 0.25f, 0.f);
	const FLinearColor StrikeColor(1.f, 0.9f, 0.6f);
	const FLinearColor RitualColor(0.6f, 0.1f, 1.f);
	const FLinearColor StunColor(0.6f, 0.6f, 0.65f);
	const FLinearColor AimColor(1.f, 0.05f, 0.02f);
	const FLinearColor EyeColor(2.5f, 0.4f, 6.f);
	constexpr float LungeTime = 0.28f;
}

AigruliaEnemy::AigruliaEnemy(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UigruliaEnemyMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	// ШІ: контролер з'являється сам (і для розставлених на рівні, і для заспавнених). Існує тільки на сервері
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); // ворог за спиною не смикає камеру гравця
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
	GetCharacterMovement()->bUseRVOAvoidance = true; // щоб не штовхалися
	GetCharacterMovement()->AvoidanceConsiderationRadius = 200.f;

	// Модель дивиться вздовж +Y, тому повертаємо її вперед
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f), FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Тимчасове тіло й меч зі стандартних фігур рушія
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FlatMaterial(TEXT("/Game/LevelPrototyping/Materials/M_FlatCol.M_FlatCol"));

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

	WeaponPart = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponPart"));
	WeaponPart->SetupAttachment(SwordPivot);
	WeaponPart->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	HeadPart = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadPart"));
	HeadPart->SetupAttachment(GetMesh());
	HeadPart->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ShieldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShieldMesh"));
	ShieldMesh->SetupAttachment(GetCapsuleComponent());
	ShieldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShieldMesh->SetVisibility(false);

	AimLine = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AimLine"));
	AimLine->SetupAttachment(GetCapsuleComponent());
	AimLine->SetUsingAbsoluteLocation(true);
	AimLine->SetUsingAbsoluteRotation(true);
	AimLine->SetUsingAbsoluteScale(true);
	AimLine->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AimLine->SetCastShadow(false);
	AimLine->SetVisibility(false);
	if (CubeMesh.Succeeded())
	{
		ShieldMesh->SetStaticMesh(CubeMesh.Object);
		AimLine->SetStaticMesh(CubeMesh.Object);
	}

	CoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoreMesh"));
	CoreMesh->SetupAttachment(GetCapsuleComponent());
	CoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoreMesh->SetRelativeLocation(FVector(0.f, 0.f, -20.f));
	CoreMesh->SetRelativeScale3D(FVector(0.45f));
	CoreMesh->SetVisibility(false);
	if (SphereMesh.Succeeded())
	{
		CoreMesh->SetStaticMesh(SphereMesh.Object);
	}

	const auto MakePart = [this](const TCHAR* Name, UStaticMesh* Shape)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(GetMesh());
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		Part->SetVisibility(false);
		Part->SetStaticMesh(Shape);
		return Part;
	};
	EyeLeft = MakePart(TEXT("EyeLeft"), SphereMesh.Object);
	EyeRight = MakePart(TEXT("EyeRight"), SphereMesh.Object);
	OffhandMesh = MakePart(TEXT("OffhandMesh"), CubeMesh.Object);

	if (FlatMaterial.Succeeded())
	{
		OffhandMesh->SetMaterial(0, FlatMaterial.Object);
		BodyMesh->SetMaterial(0, FlatMaterial.Object);
		SwordMesh->SetMaterial(0, FlatMaterial.Object);
		CoreMesh->SetMaterial(0, FlatMaterial.Object);
		ShieldMesh->SetMaterial(0, FlatMaterial.Object);
		AimLine->SetMaterial(0, FlatMaterial.Object);
		WeaponPart->SetMaterial(0, FlatMaterial.Object);
		HeadPart->SetMaterial(0, FlatMaterial.Object);
	}

	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	Status = CreateDefaultSubobject<UigruliaStatusComponent>(TEXT("Status"));
	AttributeSet = CreateDefaultSubobject<UigruliaAttributeSet>(TEXT("AttributeSet"));
}

UAbilitySystemComponent* AigruliaEnemy::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AigruliaEnemy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AigruliaEnemy, Life);
	DOREPLIFETIME(AigruliaEnemy, AttackPhase);
	DOREPLIFETIME(AigruliaEnemy, Affix);
	DOREPLIFETIME(AigruliaEnemy, bSecondStrike);
	DOREPLIFETIME(AigruliaEnemy, AttackIndex);
	DOREPLIFETIME(AigruliaEnemy, PhaseDuration);
	DOREPLIFETIME(AigruliaEnemy, Target);
	DOREPLIFETIME(AigruliaEnemy, RitualTarget);
	DOREPLIFETIME_CONDITION(AigruliaEnemy, EnemyData, COND_InitialOnly);
}

const UigruliaEnemyData* AigruliaEnemy::GetData() const
{
	return EnemyData ? EnemyData.Get() : GetDefault<UigruliaEnemyData>();
}

void AigruliaEnemy::BeginPlay()
{
	Super::BeginPlay();

	GetCharacterMovement()->MaxWalkSpeed = GetData()->RunSpeed;
	GetCharacterMovement()->RotationRate = FRotator(0.f, GetData()->TurnSpeed, 0.f);

	ShieldMaterial = ShieldMesh->CreateDynamicMaterialInstance(0);
	AimMaterial = AimLine->CreateDynamicMaterialInstance(0);
	BodyMaterial = BodyMesh->CreateDynamicMaterialInstance(0);
	if (UMaterialInstanceDynamic* CoreMaterial = CoreMesh->CreateDynamicMaterialInstance(0))
	{
		CoreMaterial->SetVectorParameterValue(ColorParam, CoreColor);
	}
	ApplyModel();
	OnRep_Life(); // ворог міг з'явитися в клієнта вже розбитим

	AbilitySystemComponent->InitAbilityActorInfo(this, this);

	if (HasAuthority())
	{
		if (IsElite() && GetData()->Affixes.Num() > 0)
		{
			Affix = GetData()->Affixes[FMath::RandHelper(GetData()->Affixes.Num())];
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] elite %s, affix %s"), *GetName(), igruliaAffix::GetName(Affix));
			UpdateVisuals();
		}
		if (IsShadow())
		{
			CooldownRemaining = 1.5f; // спершу гравець бачить, хто прийшов
		}
		Home = GetActorLocation();
		const float MaxHealth = GetData()->MaxHealth;
		AbilitySystemComponent->AddLooseGameplayTag(igruliaTags::TeamEnemy());
		AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetMaxHealthAttribute(), MaxHealth);
		AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetHealthAttribute(), MaxHealth);
		AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(
			UigruliaAttributeSet::GetHealthAttribute()).AddUObject(this, &AigruliaEnemy::OnHealthChanged);

		if (UigruliaSquadSubsystem* Squad = GetWorld()->GetSubsystem<UigruliaSquadSubsystem>())
		{
			Squad->RegisterEnemy(this);
		}
	}
}

void AigruliaEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UigruliaSquadSubsystem* Squad = GetWorld()->GetSubsystem<UigruliaSquadSubsystem>())
	{
		Squad->UnregisterEnemy(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AigruliaEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateAimLine();
	if (ShieldFlash > 0.f)
	{
		ShieldFlash -= DeltaSeconds;
		if (ShieldFlash <= 0.f)
		{
			UpdateVisuals();
		}
	}

	// ----- Далі тільки сервер -----
	if (!HasAuthority() || IsDead())
	{
		return;
	}
	if (Life == EigruliaEnemyLife::Broken)
	{
		TickBroken(DeltaSeconds);
		return;
	}

	// Запас: стрибок не вдався (застряг на виступі)
	if (bLeaping)
	{
		LeapTime += DeltaSeconds;
		if (LeapTime > 3.f || (LeapTime > 0.3f && GetCharacterMovement()->IsMovingOnGround()))
		{
			EndLeap();
		}
	}

	CheckStuck(DeltaSeconds);

	CooldownRemaining -= DeltaSeconds;
	RitualCooldownRemaining -= DeltaSeconds;
	PhaseTimeRemaining -= DeltaSeconds;

	switch (AttackPhase)
	{
	case EigruliaAttackPhase::Idle:
		if (bAttackOrdered)
		{
			TickApproach(DeltaSeconds);
		}
		break;

	case EigruliaAttackPhase::Signal:
		FaceTarget(DeltaSeconds);
		// Запас: зазвичай сигнал завершує наказ координатора
		if (PhaseTimeRemaining <= -0.5f)
		{
			SetAttackPhase(EigruliaAttackPhase::Idle, 0.f);
		}
		break;

	case EigruliaAttackPhase::Windup:
		// Напрямок хвилі видно на підлозі, і в останню мить він уже не міняється
		if ((!GetAttack(AttackIndex).bWave && GetAttack(AttackIndex).Lunge <= 0.f) || PhaseTimeRemaining > 0.45f)
		{
			FaceTarget(DeltaSeconds);
		}
		// Асасин у серії крокує за ціллю
		if (IsShadow() && Target && FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) > 120.f)
		{
			GetCharacterMovement()->MaxWalkSpeed = GetData()->CircleSpeed;
			AddMovementInput(GetActorForwardVector());
		}
		if (PhaseTimeRemaining <= 0.f)
		{
			if (bFeint)
			{
				// Обман: замахнувся, але не вдарив
				ResetAction(0.6f);
			}
			else if (bShootOrdered)
			{
				DoShoot();
				ResetAction(GetData()->AttackCooldown);
			}
			else
			{
				bLungeHit = GetAttack(AttackIndex).Lunge <= 0.f;
				if (bLungeHit)
				{
					DoStrike();
				}
				SetAttackPhase(EigruliaAttackPhase::Strike, !bLungeHit ? LungeTime : GetData()->ComboHits > 1 ? 0.18f : 0.25f);
			}
		}
		break;

	case EigruliaAttackPhase::Strike:
		if (!bLungeHit)
		{
			// Випад: летить, поки не вперся в когось, і б'є там, де зупинився
			const FVector Step = GetActorForwardVector() * GetAttack(AttackIndex).Lunge * FMath::Min(DeltaSeconds, 0.05f) / LungeTime;
			const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
			FNavLocation OnNav;
			if (!Nav || Nav->ProjectPointToNavigation(GetNavAgentLocation() + Step, OnNav, FVector(60.f, 60.f, 120.f)))
			{
				AddActorWorldOffset(Step, true);
			}
		}
		if (PhaseTimeRemaining <= 0.f)
		{
			if (!bLungeHit)
			{
				bLungeHit = true;
				DoStrike();
			}
			const FigruliaEnemyAttack Attack = GetAttack(AttackIndex);
			if (Attack.bWave && !bSecondStrike && AttributeSet->GetHealth() <= AttributeSet->GetMaxHealth() * GetData()->EnragedHealth)
			{
				// Друга хвиля навхрест: перша вертикальна, ця горизонтальна
				bSecondStrike = true;
				SetAttackPhase(EigruliaAttackPhase::Windup, 0.85f);
			}
			else if (AttackIndex == 0 && ComboStep + 1 < GetData()->ComboHits)
			{
				++ComboStep;
				SetAttackPhase(EigruliaAttackPhase::Windup, GetData()->SecondWindupTime);
			}
			else if (IsShadow())
			{
				ResetAction(GetData()->AttackCooldown);
				LeapBack();
			}
			else if (bSecondStrike && !Attack.bWave)
			{
				bAttackOrdered = false;
				SetAttackPhase(EigruliaAttackPhase::Recover, GetData()->DoubleStrikeRecovery);
			}
			else if (AttackIndex == 0 && GetData()->ComboHits > 1)
			{
				bAttackOrdered = false;
				SetAttackPhase(EigruliaAttackPhase::Recover, GetData()->DoubleStrikeRecovery);
			}
			else if (GetAttack(AttackIndex).RecoveryTime > 0.f)
			{
				bAttackOrdered = false;
				SetAttackPhase(EigruliaAttackPhase::Recover, GetAttack(AttackIndex).RecoveryTime);
			}
			else if (AttackIndex == 0 && FMath::FRand() < GetData()->DoubleStrikeChance)
			{
				bSecondStrike = true;
				SetAttackPhase(EigruliaAttackPhase::Windup, GetData()->SecondWindupTime);
			}
			else
			{
				ResetAction(GetData()->AttackCooldown);
			}
		}
		break;

	case EigruliaAttackPhase::Ritual:
		TickRitual();
		break;

	case EigruliaAttackPhase::Special:
		if (PhaseTimeRemaining <= 0.f)
		{
			EndSpecial();
		}
		break;

	case EigruliaAttackPhase::Vanish:
		if (PhaseTimeRemaining <= 0.f)
		{
			Emerge();
		}
		break;

	case EigruliaAttackPhase::Emerge:
		FaceTarget(DeltaSeconds);
		if (PhaseTimeRemaining <= 0.f)
		{
			SetAttackPhase(EigruliaAttackPhase::Idle, 0.f);
			OrderAttack(0.f, false);
			ApproachTimeRemaining = 1.5f; // втік від засідки: не женеться, а ховається знову
		}
		break;

	case EigruliaAttackPhase::Stunned:
	case EigruliaAttackPhase::Recover:
		if (PhaseTimeRemaining <= 0.f)
		{
			ResetAction(GetData()->AttackCooldown);
		}
		break;
	}
}

void AigruliaEnemy::TickApproach(float DeltaSeconds)
{
	AttackDelay -= DeltaSeconds;
	if (AttackDelay > 0.f || GetCharacterMovement()->IsFalling())
	{
		return;
	}

	if (bShootOrdered)
	{
		StopMoving();
		SetAttackPhase(EigruliaAttackPhase::Windup, GetData()->WindupTime);
		return;
	}

	// Ціль втекла або недосяжна: віддаємо дозвіл іншому
	ApproachTimeRemaining -= DeltaSeconds;
	if (!Target || ApproachTimeRemaining <= 0.f || !IsInLeash(GetActorLocation()))
	{
		ResetAction(0.5f);
		return;
	}

	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	const int32 Chosen = FMath::Abs(ToTarget.Z) < 120.f ? ChooseAttack(ToTarget.Size2D()) : -1;
	if (Chosen >= 0)
	{
		StopMoving();
		AttackIndex = static_cast<uint8>(Chosen);
		AttackReadyTime.Add(Chosen, GetWorld()->GetTimeSeconds() + GetAttack(Chosen).Cooldown);
		SetAttackPhase(EigruliaAttackPhase::Windup, GetAttack(Chosen).WindupTime * (bFeint ? 0.6f : 1.f));
		if (GetAttack(Chosen).bSlam)
		{
			// Коло на підлозі: звідси треба вийти
			FigruliaFxData Ring;
			Ring.Shape = EigruliaFxShape::Ring;
			Ring.Size = GetAttack(Chosen).Reach;
			Ring.Color = FLinearColor(1.f, 0.15f, 0.02f);
			Ring.Life = PhaseDuration;
			Ring.bSteady = true;
			SlamRing = AigruliaFx::Spawn(GetWorld(), GetNavAgentLocation() + FVector(0.f, 0.f, 4.f), Ring);
		}
		return;
	}

	RepathTimer -= DeltaSeconds;
	if (RepathTimer <= 0.f)
	{
		RepathTimer = 0.25f;
		SetStrafing(false);
		GetCharacterMovement()->MaxWalkSpeed = GetData()->RunSpeed;
		if (AAIController* AI = GetAI())
		{
			AI->MoveToActor(Target, GetData()->AttackRange * 0.6f, false);
			LastMoveGoal = FVector::ZeroVector;
		}
	}
}

bool AigruliaEnemy::IsAttacking() const
{
	return bAttackOrdered || AttackPhase == EigruliaAttackPhase::Windup || AttackPhase == EigruliaAttackPhase::Strike
		|| AttackPhase == EigruliaAttackPhase::Vanish || AttackPhase == EigruliaAttackPhase::Emerge;
}

void AigruliaEnemy::OrderIdle()
{
	if (!IsBusy())
	{
		Target = nullptr;
		StopMoving();
	}
}

void AigruliaEnemy::OrderHold(const FVector& Location)
{
	const float Dist = FVector::Dist2D(Location, GetActorLocation());
	SetStrafing(true);
	if (Dist > 70.f)
	{
		// Далеко від свого місця біжить, поруч обходить кроком
		MoveTo(Location, Dist > 500.f ? GetData()->RunSpeed : GetData()->CircleSpeed);
	}
}

void AigruliaEnemy::OrderRetreat(const FVector& Location)
{
	SetStrafing(false);
	MoveTo(Location, GetData()->RunSpeed);
}

void AigruliaEnemy::OrderAttack(float Delay, bool bInFeint)
{
	if (AttackPhase == EigruliaAttackPhase::Signal)
	{
		SetAttackPhase(EigruliaAttackPhase::Idle, 0.f);
	}
	bAttackOrdered = true;
	ComboStep = 0;
	bFeint = bInFeint;
	bSecondStrike = false;
	AttackDelay = Delay;
	ApproachTimeRemaining = 4.f;
	RepathTimer = 0.f;
}

void AigruliaEnemy::BeginSignal(float Duration)
{
	StopMoving();
	SetAttackPhase(EigruliaAttackPhase::Signal, Duration);
}

void AigruliaEnemy::ResetAction(float Cooldown)
{
	bAttackOrdered = false;
	bFeint = false;
	bSecondStrike = false;
	bShootOrdered = false;
	CooldownRemaining = Cooldown;
	SetAttackPhase(EigruliaAttackPhase::Idle, 0.f);
}

AAIController* AigruliaEnemy::GetAI() const
{
	return Cast<AAIController>(GetController());
}

void AigruliaEnemy::StopMoving()
{
	if (AAIController* AI = GetAI())
	{
		AI->StopMovement();
	}
}

void AigruliaEnemy::SetStrafing(bool bStrafe)
{
	GetCharacterMovement()->bOrientRotationToMovement = !bStrafe;
	GetCharacterMovement()->bUseControllerDesiredRotation = bStrafe;
	if (AAIController* AI = GetAI())
	{
		if (bStrafe && Target)
		{
			AI->SetFocus(Target);
		}
		else
		{
			AI->ClearFocus(EAIFocusPriority::Gameplay);
		}
	}
}

void AigruliaEnemy::MoveTo(const FVector& Location, float Speed)
{
	if (bLeaping || GetCharacterMovement()->IsFalling())
	{
		return;
	}
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	AAIController* AI = GetAI();
	if (!AI || (AI->GetMoveStatus() == EPathFollowingStatus::Moving && FVector::DistSquared(Location, LastMoveGoal) < FMath::Square(60.f)))
	{
		return; // уже йде туди
	}
	LastMoveGoal = Location;
	// Місце може бути в стіні чи над прірвою. Тоді просто підходимо ближче до цілі
	if (AI->MoveToLocation(Location, 40.f, false) == EPathFollowingRequestResult::Failed && Target)
	{
		AI->MoveToActor(Target, 350.f, false);
	}
}

void AigruliaEnemy::SetAttackPhase(EigruliaAttackPhase NewPhase, float Duration)
{
	if (SlamRing.IsValid() && NewPhase != EigruliaAttackPhase::Windup)
	{
		SlamRing->Destroy(); // замах збито або удар уже пішов
	}
	AttackPhase = NewPhase;
	PhaseTimeRemaining = Duration;
	PhaseDuration = Duration;
	if (NewPhase != EigruliaAttackPhase::Idle)
	{
		// Під час дії поворотом керує тільки FaceTarget: удар можна обійти
		GetCharacterMovement()->bOrientRotationToMovement = false;
		GetCharacterMovement()->bUseControllerDesiredRotation = false;
	}
	UpdateVisuals(); // на сервері OnRep не викликається сам
}

void AigruliaEnemy::FaceTarget(float DeltaSeconds)
{
	if (!Target)
	{
		return;
	}
	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	const FRotator Wanted(0.f, ToTarget.Rotation().Yaw, 0.f);
	SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Wanted, DeltaSeconds, GetData()->TurnSpeed * 0.6f));
}

FigruliaEnemyAttack AigruliaEnemy::GetAttack(int32 Index) const
{
	const UigruliaEnemyData* Data = GetData();
	if (Data->ExtraAttacks.IsValidIndex(Index - 1))
	{
		return Data->ExtraAttacks[Index - 1];
	}
	FigruliaEnemyAttack Main;
	Main.Damage = Data->AttackDamage;
	Main.Reach = Data->AttackRange;
	Main.Radius = Data->AttackRadius;
	Main.WindupTime = Data->WindupTime;
	return Main;
}

int32 AigruliaEnemy::ChooseAttack(float Distance) const
{
	TArray<int32> Fits;
	for (int32 i = 0; i <= GetData()->ExtraAttacks.Num(); ++i)
	{
		const FigruliaEnemyAttack Attack = GetAttack(i);
		if (IsAttackAllowed(Attack) && Distance <= (Attack.Reach + Attack.Lunge) * 0.85f && Distance >= Attack.MinDistance && GetWorld()->GetTimeSeconds() >= AttackReadyTime.FindRef(i))
		{
			if (Attack.bWave)
			{
				return i; // сигнатурний прийом, щойно готовий
			}
			// Упритул щитоносець частіше відштовхує
			if (Attack.bWithShield && FMath::FRand() < 0.5f)
			{
				return i;
			}
			Fits.Add(i);
		}
	}
	return Fits.IsEmpty() ? -1 : Fits[FMath::RandHelper(Fits.Num())];
}

bool AigruliaEnemy::IsRanged() const
{
	return GetData()->bRanged;
}

bool AigruliaEnemy::IsPriest() const
{
	return GetData()->bPriest;
}

void AigruliaEnemy::BeginRitual(AigruliaEnemy* Core)
{
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s starts RITUAL on %s"), *GetName(), *GetNameSafe(Core));
	StopMoving();
	RitualTarget = Core;
	SetAttackPhase(EigruliaAttackPhase::Ritual, GetData()->RitualTime);
}

void AigruliaEnemy::TickRitual()
{
	// Ядро добили: піднімати нікого
	if (!RitualTarget || !RitualTarget->AwaitsPriest())
	{
		ResetAction(0.5f);
		return;
	}
	const FVector ToCore = RitualTarget->GetActorLocation() - GetActorLocation();
	SetActorRotation(FRotator(0.f, ToCore.Rotation().Yaw, 0.f));

	if (PhaseTimeRemaining <= 0.f)
	{
		AigruliaEnemy* Fallen = RitualTarget;
		Fallen->bRevivedByPriest = true;
		Fallen->Reassemble();
		RitualCooldownRemaining = GetData()->RitualCooldown;
		ResetAction(1.f);
	}
}

bool AigruliaEnemy::IsShadow() const
{
	return GetData()->bShadow;
}

void AigruliaEnemy::BeginVanish()
{
	StopMoving();
	GetCharacterMovement()->StopMovementImmediately();
	AigruliaFx::Burst(GetWorld(), GetActorLocation(), 130.f, CoreColor, 0.5f);
	SetAttackPhase(EigruliaAttackPhase::Vanish, GetData()->VanishTime);
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s VANISHES"), *GetName());
}

void AigruliaEnemy::Emerge()
{
	const UigruliaSquadSubsystem* Squads = GetWorld()->GetSubsystem<UigruliaSquadSubsystem>();
	if (AigruliaCharacter* Lonely = Squads ? Squads->FindLoneliestPlayer() : nullptr)
	{
		Target = Lonely;
	}
	if (!Target)
	{
		ResetAction(1.f);
		return;
	}

	// За спиною, а якщо там стіна чи прірва, то збоку
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const FVector Center = Target->GetActorLocation();
	const FVector Feet = Target->GetNavAgentLocation();
	const float Back = Target->GetBaseAimRotation().Yaw + 180.f;
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	for (const float Turn : { 0.f, 25.f, -25.f, 50.f, -50.f, 80.f, -80.f })
	{
		FNavLocation Spot;
		const FVector Wanted = Feet + FRotator(0.f, Back + Turn, 0.f).Vector() * GetData()->EmergeDistance;
		if (!Nav || !Nav->ProjectPointToNavigation(Wanted, Spot, FVector(50.f, 50.f, 120.f)))
		{
			continue;
		}
		const FVector Place = Spot.Location + FVector(0.f, 0.f, HalfHeight + 3.f);
		if (!GetWorld()->LineTraceTestByObjectType(Center, Place, FCollisionObjectQueryParams(ECC_WorldStatic))
			&& TeleportTo(Place, FRotator(0.f, (Center - Place).Rotation().Yaw, 0.f)))
		{
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s EMERGES behind %s, angle %.0f"), *GetName(), *Target->GetName(), Turn);
			SetAttackPhase(EigruliaAttackPhase::Emerge, GetData()->EmergeTime);
			return;
		}
	}

	// Гравець у повітрі або в кутку: чекає в тіні далі, але не вічно
	if (PhaseTimeRemaining > -3.f)
	{
		return;
	}
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s found no way behind %s"), *GetName(), *Target->GetName());
	ResetAction(1.f);
}

void AigruliaEnemy::LeapBack()
{
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav || !Target || GetCharacterMovement()->IsFalling())
	{
		return;
	}
	const FVector Feet = GetNavAgentLocation();
	const float Away = (Feet - Target->GetNavAgentLocation()).Rotation().Yaw;
	for (const float Turn : { 0.f, 35.f, -35.f, 70.f, -70.f, 110.f, -110.f })
	{
		FNavLocation Spot;
		if (Nav->ProjectPointToNavigation(Feet + FRotator(0.f, Away + Turn, 0.f).Vector() * 600.f, Spot, FVector(80.f, 80.f, 150.f))
			&& !GetWorld()->LineTraceTestByObjectType(GetActorLocation(), Spot.Location + FVector(0.f, 0.f, 100.f), FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			LeapTo(Spot.Location, nullptr);
			return;
		}
	}
}

void AigruliaEnemy::UpdateShadow()
{
	if (!IsShadow())
	{
		return;
	}
	const bool bInShadow = Life == EigruliaEnemyLife::Active && IsVanished();
	GetMesh()->SetHiddenInGame(bInShadow, true);
	BodyMesh->SetHiddenInGame(bInShadow);
	SwordPivot->SetHiddenInGame(bInShadow, true);
	if (!bLeaping)
	{
		// У тіні крізь нього проходять і удари, і гравці
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, bInShadow ? ECR_Ignore : ECR_Block);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldDynamic, bInShadow ? ECR_Ignore : ECR_Block);
	}

	if (AttackPhase == EigruliaAttackPhase::Emerge && LastSeenPhase != AttackPhase && GetNetMode() != NM_DedicatedServer && GetData()->EmergeSound)
	{
		// Жертва чує голосніше за інших
		const bool bMine = Target && Target->IsLocallyControlled();
		UGameplayStatics::PlaySoundAtLocation(this, GetData()->EmergeSound, GetActorLocation(), bMine ? 1.f : 0.35f);
	}
	LastSeenPhase = AttackPhase;
}

bool AigruliaEnemy::HasShield() const
{
	return GetData()->bHasShield;
}

bool AigruliaEnemy::IsShieldUp() const
{
	return GetData()->bHasShield && Life == EigruliaEnemyLife::Active
		&& (AttackPhase == EigruliaAttackPhase::Idle || AttackPhase == EigruliaAttackPhase::Signal
			|| (AttackPhase != EigruliaAttackPhase::Recover && GetAttack(AttackIndex).bWithShield));
}

bool AigruliaEnemy::IsElite() const
{
	return GetData()->bElite;
}

void AigruliaEnemy::Stun(float Duration)
{
	if (!CanFight() || IsElite() || bLeaping)
	{
		return;
	}
	if (AttackPhase == EigruliaAttackPhase::Ritual)
	{
		RitualCooldownRemaining = GetData()->RitualCooldown;
	}
	StopMoving();
	ResetAction(0.f);
	SetAttackPhase(EigruliaAttackPhase::Stunned, Duration);
}

void AigruliaEnemy::HandleParried()
{
	Stun(UigruliaBalance::Get().ParryStun);
}

void AigruliaEnemy::ForceStun(float Duration)
{
	if (CanFight() && !bLeaping)
	{
		StopMoving();
		ResetAction(0.f);
		SetAttackPhase(EigruliaAttackPhase::Stunned, Duration);
	}
}

bool AigruliaEnemy::IsInLeash(const FVector& Location) const
{
	return GetData()->LeashRadius <= 0.f || FVector::Dist2D(Location, Home) < GetData()->LeashRadius;
}

bool AigruliaEnemy::IsAttackAllowed(const FigruliaEnemyAttack& Attack) const
{
	return true;
}

void AigruliaEnemy::EndSpecial()
{
	ResetAction(0.5f);
}

float AigruliaEnemy::GetIncomingDamageScale(const FGameplayTagContainer& Types, const UAbilitySystemComponent* Attacker)
{
	if (AigruliaPlayerState* Player = Attacker ? Cast<AigruliaPlayerState>(Attacker->GetOwnerActor()) : nullptr)
	{
		LastAttacker = Player;
	}
	bLastHitFromStatus = Types.HasTag(igruliaTags::DamageStatus());

	// Відкрите ядро гасне від будь-якої шкоди
	if (Life != EigruliaEnemyLife::Active)
	{
		return 1.f;
	}
	if (IsVanished())
	{
		return 0.f;
	}

	float Scale = GetData()->GetDamageMultiplier(Types) * Status->GetDamageTakenScale();
	const AActor* Source = Attacker ? Attacker->GetAvatarActor() : nullptr;
	if (Source && Source != this && !IsInLeash(Source->GetActorLocation()))
	{
		return 0.f; // звідти, куди він не піде, його не вбити
	}
	if (Source && Source != this && IsShieldUp() && !Types.HasTag(igruliaTags::DamageStatus()))
	{
		const FVector ToSource = (Source->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (FVector::DotProduct(GetActorForwardVector(), ToSource) > FMath::Cos(FMath::DegreesToRadians(GetData()->ShieldHalfAngle)))
		{
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s BLOCKED with shield"), *GetName());
			Multicast_ShieldBlocked();
			Scale *= 1.f - GetData()->ShieldBlock;
			if (UigruliaSquadSubsystem* Squad = GetWorld()->GetSubsystem<UigruliaSquadSubsystem>())
			{
				Squad->Alert(this);
			}
		}
	}
	return Scale;
}

void AigruliaEnemy::Multicast_ShieldBlocked_Implementation()
{
	ShieldFlash = 0.15f;
	UpdateVisuals();
}

void AigruliaEnemy::DoStrike()
{
	FigruliaEnemyAttack Attack = GetAttack(AttackIndex);
	if (AttackIndex == 0 && ComboStep + 1 < GetData()->ComboHits)
	{
		Attack.Damage *= GetData()->ComboDamageScale; // останній удар серії найсильніший
	}
	if (Attack.bWave)
	{
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s DARK WAVE%s"), *GetName(), bSecondStrike ? TEXT(" (second, wide)") : TEXT(""));
		AigruliaDarkWave::Launch(this, Attack.Damage, Attack.Reach, bSecondStrike);
		return;
	}
	if (Attack.bSlam)
	{
		DoSlam(Attack);
		return;
	}
	const FVector Start = GetActorLocation() + GetActorForwardVector() * 40.f;
	const FVector End = GetActorLocation() + GetActorForwardVector() * FMath::Max(Attack.Reach * 1.1f - Attack.Radius, 41.f);

#if ENABLE_DRAW_DEBUG
	DrawDebugSphere(GetWorld(), End, Attack.Radius, 12, FColor::Orange, false, 0.4f);
#endif

	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyStrike), false, this);
	GetWorld()->SweepMultiByChannel(Hits, Start, End, FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeSphere(Attack.Radius), Params, FCollisionResponseParams(ECR_Overlap));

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
		if (!VictimASC || igruliaTags::AreAllies(AbilitySystemComponent, VictimASC))
		{
			continue;
		}

		// Той самий шлях шкоди, що й у гравців
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s hits %s for %.0f (attack %d)"), *GetName(), *Victim->GetName(), Attack.Damage, AttackIndex);
		if (igruliaDamage::Hit(AbilitySystemComponent, VictimASC, Attack.Damage, igruliaTags::DamagePhysical()) && Attack.Knockback > 0.f)
		{
			if (ACharacter* Character = Cast<ACharacter>(Victim))
			{
				const FVector Away = (Victim->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
				Character->LaunchCharacter(Away * Attack.Knockback + FVector(0.f, 0.f, 150.f), true, true);
			}
		}
	}
}

void AigruliaEnemy::DoSlam(const FigruliaEnemyAttack& Attack)
{
	const FVector Feet = GetNavAgentLocation();
	FigruliaFxData Ring;
	Ring.Shape = EigruliaFxShape::Ring;
	Ring.Size = Attack.Reach;
	Ring.Color = FLinearColor(2.f, 0.5f, 0.1f);
	AigruliaFx::Spawn(GetWorld(), Feet + FVector(0.f, 0.f, 6.f), Ring);

	int32 Hits = 0;
	for (TActorIterator<AigruliaCharacter> It(GetWorld()); It; ++It)
	{
		AigruliaCharacter* Player = *It;
		// Хто в повітрі, того хвиля по землі не дістає
		if (FVector::Dist2D(Player->GetActorLocation(), Feet) > Attack.Reach || FMath::Abs(Player->GetNavAgentLocation().Z - Feet.Z) > 90.f
			|| GetWorld()->LineTraceTestByObjectType(GetActorLocation(), Player->GetActorLocation(), FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			continue;
		}
		if (igruliaDamage::Hit(AbilitySystemComponent, Player->GetAbilitySystemComponent(), Attack.Damage, igruliaTags::DamagePhysical()))
		{
			++Hits;
			const FVector Away = (Player->GetActorLocation() - Feet).GetSafeNormal2D();
			Player->LaunchCharacter(Away * Attack.Knockback + FVector(0.f, 0.f, 220.f), true, true);
			AigruliaLantern* Lantern = Player->IsCarrying() ? AigruliaLantern::Find(GetWorld()) : nullptr;
			if (Lantern)
			{
				Lantern->Drop();
			}
		}
	}
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s SLAM hits %d"), *GetName(), Hits);
}

void AigruliaEnemy::OrderShoot(float Delay)
{
	OrderAttack(Delay, false);
	bShootOrdered = true;
	AttackIndex = 0;
}

void AigruliaEnemy::DoShoot()
{
	if (!Target)
	{
		return;
	}
	const FVector From = GetActorLocation() + FVector(0.f, 0.f, 40.f) + GetActorForwardVector() * 50.f;
	const bool bOrb = IsPriest();
	UClass* ShotClass = bOrb ? AigruliaDarkOrb::StaticClass() : AigruliaArrow::StaticClass();
	const float ShotSpeed = bOrb ? AigruliaDarkOrb::OrbSpeed : AigruliaArrow::Speed;

	// Неповне випередження: від стріли можна піти, якщо змінити напрямок
	FVector Aim = Target->GetActorLocation();
	Aim += Target->GetVelocity() * FVector(1.f, 1.f, 0.f) * (FVector::Dist(From, Aim) / ShotSpeed) * (bOrb ? 0.4f : 0.6f);

	const FTransform Transform((Aim - From).Rotation(), From);
	AigruliaArrow* Arrow = GetWorld()->SpawnActorDeferred<AigruliaArrow>(ShotClass, Transform, this, this,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Arrow)
	{
		Arrow->Damage = GetData()->AttackDamage;
		Arrow->FinishSpawning(Transform);
	}
	++ShotsFired;
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s SHOOTS, height %+.0f"), *GetName(), GetActorLocation().Z - Target->GetActorLocation().Z);
}

void AigruliaEnemy::UpdateAimLine()
{
	// Праведник: промінь тьми тягнеться до ядра
	const AigruliaEnemy* Fallen = Life == EigruliaEnemyLife::Active ? GetRitualTarget() : nullptr;
	if (AimMaterial)
	{
		AimMaterial->SetVectorParameterValue(ColorParam, Fallen ? RitualColor : AimColor);
	}
	if (Fallen)
	{
		const FVector From = GetActorLocation() + FVector(0.f, 0.f, 40.f);
		const FVector To = Fallen->GetActorLocation() - FVector(0.f, 0.f, 20.f);
		AimLine->SetVisibility(true);
		AimLine->SetWorldLocationAndRotation((From + To) * 0.5f, (To - From).Rotation());
		AimLine->SetWorldScale3D(FVector(FVector::Dist(From, To) / 100.f, 0.1f, 0.1f));
		return;
	}

	// Чорний лицар: смуга на підлозі показує, де пройде хвиля
	if (Life == EigruliaEnemyLife::Active && AttackPhase == EigruliaAttackPhase::Windup && GetAttack(AttackIndex).bWave)
	{
		const float Length = GetAttack(AttackIndex).Reach;
		AimMaterial->SetVectorParameterValue(ColorParam, igruliaAffix::GetColor(Affix));
		AimLine->SetVisibility(true);
		AimLine->SetWorldLocationAndRotation(GetActorLocation() + GetActorForwardVector() * (Length * 0.5f) - FVector(0.f, 0.f, 94.f),
			FRotator(0.f, GetActorRotation().Yaw, 0.f));
		AimLine->SetWorldScale3D(FVector(Length / 100.f, AigruliaDarkWave::GetWidth(bSecondStrike) / 100.f, 0.02f));
		return;
	}

	// Випад: доріжка, якою він пролетить
	if (Life == EigruliaEnemyLife::Active && AttackPhase == EigruliaAttackPhase::Windup && GetAttack(AttackIndex).Lunge > 0.f)
	{
		const float Length = GetAttack(AttackIndex).Lunge + GetAttack(AttackIndex).Reach;
		AimMaterial->SetVectorParameterValue(ColorParam, WindupColor);
		AimLine->SetVisibility(true);
		AimLine->SetWorldLocationAndRotation(GetActorLocation() + GetActorForwardVector() * (Length * 0.5f) - FVector(0.f, 0.f, 94.f),
			FRotator(0.f, GetActorRotation().Yaw, 0.f));
		AimLine->SetWorldScale3D(FVector(Length / 100.f, GetAttack(AttackIndex).Radius / 50.f, 0.02f));
		return;
	}

	const bool bShow = Target && IsRanged() && Life == EigruliaEnemyLife::Active && AttackPhase == EigruliaAttackPhase::Windup;
	AimLine->SetVisibility(bShow);
	if (bShow)
	{
		const FVector From = GetActorLocation() + FVector(0.f, 0.f, 40.f);
		const FVector To = Target->GetActorLocation();
		AimLine->SetWorldLocationAndRotation((From + To) * 0.5f, (To - From).Rotation());
		AimLine->SetWorldScale3D(FVector(FVector::Dist(From, To) / 100.f, 0.025f, 0.025f));
	}
}

void AigruliaEnemy::LeapTo(const FVector& Dest, UBaseGeneratedNavLinksProxy* Link)
{
	// Дуга, вершина якої трохи вища за обидва кінці: спершу піднявся над краєм, потім опустився на нього
	const FVector Start = GetActorLocation();
	const FVector End = Dest + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f);
	const float Gravity = FMath::Max(-GetCharacterMovement()->GetGravityZ(), 1.f);
	const float Apex = FMath::Max(Start.Z, End.Z) + 100.f;
	const float Up = FMath::Sqrt(2.f * (Apex - Start.Z) / Gravity);
	const float Down = FMath::Sqrt(2.f * (Apex - End.Z) / Gravity);
	FVector LeapVelocity = (End - Start) / (Up + Down);
	LeapVelocity.Z = Gravity * Up;

	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s LEAPS %.0f cm %s"), *GetName(), FMath::Abs(End.Z - Start.Z), End.Z > Start.Z ? TEXT("up") : TEXT("down"));
	bLeaping = true;
	LeapTime = 0.f;
	LeapLink = Link;

	// У польоті не чіпляється за інших, інакше зупиняється на півдорозі
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	LaunchCharacter(LeapVelocity, true, true);
}

void AigruliaEnemy::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (HasAuthority() && bLeaping)
	{
		EndLeap();
	}
}

void AigruliaEnemy::CheckStuck(float DeltaSeconds)
{
	if (bLeaping || AttackPhase != EigruliaAttackPhase::Idle || !GetCharacterMovement()->IsMovingOnGround() || GetVelocity().SizeSquared2D() > 100.f)
	{
		StuckTime = 0.f;
		return;
	}
	StuckTime += DeltaSeconds;
	if (StuckTime < 1.f)
	{
		return;
	}
	StuckTime = 0.f;

	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Spot;
	if (Nav && !Nav->ProjectPointToNavigation(GetNavAgentLocation(), Spot, FVector(25.f, 25.f, 60.f))
		&& Nav->ProjectPointToNavigation(GetNavAgentLocation(), Spot, FVector(200.f, 200.f, 120.f)))
	{
		LeapTo(Spot.Location, nullptr);
	}
}

void AigruliaEnemy::EndLeap()
{
	bLeaping = false;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	LastMoveGoal = FVector::ZeroVector;
	AAIController* AI = GetAI();
	if (AI && AI->GetPathFollowingComponent() && LeapLink.IsValid())
	{
		AI->GetPathFollowingComponent()->FinishUsingCustomLink(LeapLink.Get());
	}
	LeapLink.Reset();
}

void AigruliaEnemy::OnRep_EnemyData()
{
	if (HasActorBegunPlay())
	{
		ApplyModel();
	}
	UpdateVisuals();
}

void AigruliaEnemy::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s Health %.0f -> %.0f"), *GetName(), Data.OldValue, Data.NewValue);

	if (Data.NewValue < Data.OldValue && Life == EigruliaEnemyLife::Active)
	{
		if (UigruliaSquadSubsystem* Squad = GetWorld()->GetSubsystem<UigruliaSquadSubsystem>())
		{
			Squad->Alert(this);
		}
	}

	if (Data.NewValue > 0.f)
	{
		if (Data.NewValue < Data.OldValue && AttackPhase == EigruliaAttackPhase::Ritual)
		{
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s ritual INTERRUPTED, stunned"), *GetName());
			RitualCooldownRemaining = GetData()->RitualCooldown;
			SetAttackPhase(EigruliaAttackPhase::Stunned, GetData()->StunTime);
		}
		else if (Data.NewValue < Data.OldValue && AttackPhase == EigruliaAttackPhase::Emerge && !bLastHitFromStatus)
		{
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s CAUGHT while emerging, stunned"), *GetName());
			SetAttackPhase(EigruliaAttackPhase::Stunned, GetData()->StunTime);
		}
		return;
	}
	// Перше падіння: збереться сам. Далі ядро лежить, лише якщо поруч є праведник, який ще може підняти
	const bool bSelf = ReassemblesUsed < GetData()->MaxReassembles;
	const UigruliaSquadSubsystem* Squads = GetWorld()->GetSubsystem<UigruliaSquadSubsystem>();
	if (Life == EigruliaEnemyLife::Active && GetData()->bHasCore
		&& (bSelf || (!bRevivedByPriest && !IsPriest() && Squads && Squads->HasPriestNear(this))))
	{
		bFinalCore = !bSelf;
		Break();
	}
	else if (Life == EigruliaEnemyLife::Active || bCoreVulnerable)
	{
		Die();
	}
}

void AigruliaEnemy::Break()
{
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s BROKEN, core exposed%s"), *GetName(), bFinalCore ? TEXT(" (waits for priest)") : TEXT(""));
	Life = EigruliaEnemyLife::Broken;
	BrokenTime = 0.f;
	bCoreVulnerable = false;
	Status->Clear();
	StopMoving();
	GetCharacterMovement()->StopMovementImmediately();
	ResetAction(0.f);
	OnRep_Life();
}

void AigruliaEnemy::TickBroken(float DeltaSeconds)
{
	BrokenTime += DeltaSeconds;

	// Ядро стає вразливим через мить, щоб той самий удар не добив його одразу
	if (!bCoreVulnerable && BrokenTime >= 0.15f)
	{
		AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetHealthAttribute(), 1.f);
		bCoreVulnerable = true;
	}
	// Світло лампади випалює темряву: ядро гасне саме
	if (bCoreVulnerable && BrokenTime >= UigruliaBalance::Get().LanternCoreTime && AigruliaLantern::IsLit(GetWorld(), GetActorLocation()))
	{
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s core BURNS in the light"), *GetName());
		Die();
		return;
	}
	if (bFinalCore)
	{
		// Чекає праведника. Поки ритуал іде, ядро не гасне
		const UigruliaSquadSubsystem* Squads = GetWorld()->GetSubsystem<UigruliaSquadSubsystem>();
		if (BrokenTime >= GetData()->FinalCoreTime && !(Squads && Squads->IsBeingRevived(this)))
		{
			Die();
		}
	}
	else if (BrokenTime >= GetData()->ReassembleTime)
	{
		++ReassemblesUsed;
		Reassemble();
	}
}

void AigruliaEnemy::Reassemble()
{
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s REASSEMBLED%s"), *GetName(), bFinalCore ? TEXT(" by priest") : TEXT(""));
	bFinalCore = false;
	bCoreVulnerable = false;
	Life = EigruliaEnemyLife::Active;
	AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetHealthAttribute(),
		GetData()->MaxHealth * GetData()->ReassembleHealthFraction);
	CooldownRemaining = 1.f;
	OnRep_Life();
}

void AigruliaEnemy::Die()
{
	if (IsDead())
	{
		return;
	}

	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s DIED"), *GetName());
	Life = EigruliaEnemyLife::Dead;
	Target = nullptr;
	AbilitySystemComponent->AddLooseGameplayTag(igruliaTags::StateDead());
	Status->Clear();
	if (AigruliaGameMode* GameMode = GetWorld()->GetAuthGameMode<AigruliaGameMode>())
	{
		GameMode->HandleEnemyKilled(this, LastAttacker.Get());
	}
	StopMoving();
	ResetAction(0.f);
	OnRep_Life();
	SetLifeSpan(CorpseLifeSpan);
}

void AigruliaEnemy::OnRep_Life()
{
	if (IsDead())
	{
		GetCharacterMovement()->DisableMovement();
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (Life == EigruliaEnemyLife::Active)
	{
		Rise();
	}
	else
	{
		Collapse();
	}
	UpdateVisuals();
}

bool AigruliaEnemy::HasModel() const
{
	return GetMesh()->GetSkeletalMeshAsset() != nullptr;
}

void AigruliaEnemy::ApplyModel()
{
	const UigruliaEnemyData* Look = GetData();
	USkeletalMeshComponent* Model = GetMesh();
	Model->SetSkeletalMesh(Look->Mesh);
	if (!HasModel())
	{
		return;
	}
	Model->SetAnimInstanceClass(UigruliaEnemyAnim::StaticClass());
	Model->SetRelativeScale3D(FVector(Look->MeshScale));
	BodyMesh->SetVisibility(false);

	for (int32 i = 0; i < Model->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* Tinted = Model->CreateDynamicMaterialInstance(i))
		{
			Tinted->SetVectorParameterValue(TEXT("Paint Tint"), Look->BodyColor);
		}
	}
	if (Look->GlowMaterial)
	{
		GlowMaterial = UMaterialInstanceDynamic::Create(Look->GlowMaterial, this);
	}

	// ----- Зброя в руці: вісь Z уздовж леза -----
	const bool bBow = Look->WeaponStyle == EigruliaWeaponStyle::Bow;
	SwordPivot->AttachToComponent(Model, FAttachmentTransformRules::KeepRelativeTransform, bBow ? TEXT("hand_l") : TEXT("hand_r"));
	SwordPivot->SetRelativeTransform(UigruliaEnemyAnim::GetGripFrame(Model, !bBow));

	const auto Paint = [](UStaticMeshComponent* Part, const FLinearColor& Color)
	{
		if (UMaterialInstanceDynamic* Material = Part->CreateDynamicMaterialInstance(0))
		{
			Material->SetVectorParameterValue(ColorParam, Color);
		}
	};
	const FLinearColor Steel(0.3f, 0.32f, 0.36f);
	const FLinearColor Wood(0.09f, 0.045f, 0.02f);
	UStaticMesh* Cube = ShieldMesh->GetStaticMesh();
	UStaticMesh* Cylinder = BodyMesh->GetStaticMesh();
	const float Length = Look->WeaponLength;
	if (Look->WeaponMesh)
	{
		SwordMesh->EmptyOverrideMaterials();
		SwordMesh->SetStaticMesh(Look->WeaponMesh);
		SwordMesh->SetRelativeTransform(Look->WeaponOffset);
		WeaponPart->SetVisibility(false);
	}
	else
	{
		// Заглушки з простих фігур
		switch (Look->WeaponStyle)
		{
		case EigruliaWeaponStyle::Halberd:
			SwordMesh->SetStaticMesh(Cylinder);
			SwordMesh->SetRelativeTransform(FTransform(FRotator(0.f, 0.f, 0.f), FVector(0.f, 0.f, Length * 18.f), FVector(0.05f, 0.05f, Length)));
			Paint(SwordMesh, Wood);
			WeaponPart->SetStaticMesh(Cube);
			WeaponPart->SetRelativeTransform(FTransform(FRotator(0.f, 0.f, 0.f), FVector(12.f, 0.f, Length * 58.f), FVector(0.34f, 0.03f, 0.4f)));
			Paint(WeaponPart, Steel);
			break;
		case EigruliaWeaponStyle::Bow:
			SwordMesh->SetStaticMesh(Cube);
			SwordMesh->SetRelativeTransform(FTransform(FRotator(18.f, 0.f, 0.f), FVector(-9.f, 0.f, Length * 34.f), FVector(0.05f, 0.04f, Length * 0.72f)));
			Paint(SwordMesh, Wood);
			WeaponPart->SetStaticMesh(Cube);
			WeaponPart->SetRelativeTransform(FTransform(FRotator(-18.f, 0.f, 0.f), FVector(-9.f, 0.f, -Length * 34.f), FVector(0.05f, 0.04f, Length * 0.72f)));
			Paint(WeaponPart, Wood);
			break;
		case EigruliaWeaponStyle::Staff:
			SwordMesh->SetStaticMesh(Cylinder);
			SwordMesh->SetRelativeTransform(FTransform(FRotator(0.f, 0.f, 0.f), FVector(0.f, 0.f, Length * 5.f), FVector(0.05f, 0.05f, Length)));
			Paint(SwordMesh, Wood);
			WeaponPart->SetStaticMesh(CoreMesh->GetStaticMesh());
			WeaponPart->SetRelativeTransform(FTransform(FRotator(0.f, 0.f, 0.f), FVector(0.f, 0.f, Length * 55.f + 6.f), FVector(0.2f)));
			Paint(WeaponPart, CoreColor);
			break;
		case EigruliaWeaponStyle::Daggers:
			SwordMesh->SetStaticMesh(Cube);
			SwordMesh->SetRelativeTransform(FTransform(FRotator(0.f, 0.f, 0.f), FVector(0.f, 0.f, Length * 50.f - 8.f), FVector(0.07f, 0.02f, Length)));
			Paint(SwordMesh, Steel);
			WeaponPart->SetVisibility(false);
			break;
		default:
			SwordMesh->SetStaticMesh(Cube);
			SwordMesh->SetRelativeTransform(FTransform(FRotator(0.f, 0.f, 0.f), FVector(0.f, 0.f, Length * 50.f - 12.f), FVector(0.09f, 0.025f, Length)));
			Paint(SwordMesh, Steel);
			WeaponPart->SetStaticMesh(Cube);
			WeaponPart->SetRelativeTransform(FTransform(FRotator(0.f, 0.f, 0.f), FVector(0.f, 0.f, 10.f), FVector(0.3f, 0.06f, 0.05f)));
			Paint(WeaponPart, Wood);
			break;
		}
	}

	// ----- Асасин: другий кинджал і очі -----
	OffhandMesh->SetVisibility(Look->WeaponStyle == EigruliaWeaponStyle::Daggers);
	if (Look->WeaponStyle == EigruliaWeaponStyle::Daggers)
	{
		const FTransform Blade(FRotator::ZeroRotator, FVector(0.f, 0.f, Length * 50.f - 8.f), FVector(0.07f, 0.02f, Length));
		OffhandMesh->SetStaticMesh(Look->WeaponMesh ? Look->WeaponMesh.Get() : Cube);
		OffhandMesh->AttachToComponent(Model, FAttachmentTransformRules::KeepRelativeTransform, TEXT("hand_l"));
		OffhandMesh->SetRelativeTransform((Look->WeaponMesh ? Look->WeaponOffset : Blade) * UigruliaEnemyAnim::GetGripFrame(Model, false));
		if (!Look->WeaponMesh)
		{
			Paint(OffhandMesh, Steel);
		}
	}

	// ----- Шолом: зсув заданий у зручних осях, а кістка голови має свої -----
	const FReferenceSkeleton& Skeleton = Model->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 Head = Skeleton.FindBoneIndex(TEXT("head"));
	if (Look->bShadow && Look->GlowMaterial && Head != INDEX_NONE)
	{
		const FTransform Bone = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Head);
		const FTransform Upright(FRotator(0.f, 90.f, 0.f), Bone.GetLocation());
		for (UStaticMeshComponent* Eye : { EyeLeft.Get(), EyeRight.Get() })
		{
			const FTransform Offset(FRotator::ZeroRotator, Look->EyeOffset * FVector(1.f, Eye == EyeLeft ? -1.f : 1.f, 1.f), FVector(0.05f, 0.07f, 0.035f));
			Eye->AttachToComponent(Model, FAttachmentTransformRules::KeepRelativeTransform, TEXT("head"));
			Eye->SetRelativeTransform((Offset * Upright).GetRelativeTransform(Bone));
			Eye->SetMaterial(0, Look->GlowMaterial);
			if (UMaterialInstanceDynamic* Light = Eye->CreateDynamicMaterialInstance(0))
			{
				Light->SetVectorParameterValue(TEXT("Color"), EyeColor);
			}
			Eye->SetVisibility(true);
		}
	}
	HeadPart->SetVisibility(Look->HeadMesh && Head != INDEX_NONE);
	if (Look->HeadMesh && Head != INDEX_NONE)
	{
		const FTransform Bone = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Head);
		const FTransform Upright(FRotator(0.f, 90.f, 0.f), Bone.GetLocation());
		HeadPart->SetStaticMesh(Look->HeadMesh);
		HeadPart->AttachToComponent(Model, FAttachmentTransformRules::KeepRelativeTransform, TEXT("head"));
		HeadPart->SetRelativeTransform((Look->HeadOffset * Upright).GetRelativeTransform(Bone));
		Paint(HeadPart, Look->BodyColor * 0.6f);
	}
}

void AigruliaEnemy::Collapse()
{
	USkeletalMeshComponent* Model = GetMesh();
	if (bCollapsed || !HasModel() || !Model->GetPhysicsAsset())
	{
		return;
	}
	bCollapsed = true;
	// Падає тільки на землю і стіни, нікому не заважає
	Model->SetCollisionObjectType(ECC_PhysicsBody);
	Model->SetCollisionResponseToAllChannels(ECR_Ignore);
	Model->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Model->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	Model->SetSimulatePhysics(true);
	Model->SetAllPhysicsLinearVelocity(GetVelocity() * 0.3f);
}

void AigruliaEnemy::Rise()
{
	if (!bCollapsed)
	{
		return;
	}
	bCollapsed = false;

	// Запам'ятовуємо позу, в якій лежав
	USkeletalMeshComponent* Model = GetMesh();
	TMap<FName, FTransform> World;
	TArray<FName> Names;
	Model->GetBoneNames(Names);
	for (const FName& Name : Names)
	{
		World.Add(Name, Model->GetSocketTransform(Name));
	}

	Model->SetSimulatePhysics(false);
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Model->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepWorldTransform);
	Model->SetRelativeLocationAndRotation(GetBaseTranslationOffset(), GetBaseRotationOffset());
	Model->SetRelativeScale3D(FVector(GetData()->MeshScale));

	TMap<FName, FTransform> Local;
	for (const FName& Name : Names)
	{
		const FName Parent = Model->GetParentBone(Name);
		if (Parent.IsNone())
		{
			World[Name] = Model->GetComponentTransform(); // корінь лишається під капсулою
			Local.Add(Name, FTransform::Identity);
		}
		else
		{
			Local.Add(Name, World[Name].GetRelativeTransform(World[Parent]));
		}
	}
	if (UigruliaEnemyAnim* Anim = Cast<UigruliaEnemyAnim>(Model->GetAnimInstance()))
	{
		Anim->BeginRise(MoveTemp(Local));
	}
}

void AigruliaEnemy::OnRep_AttackPhase()
{
	UpdateVisuals();
}

FLinearColor AigruliaEnemy::GetRestColor() const
{
	// Еліта світиться кольором свого афікса
	return IsElite() ? igruliaAffix::GetColor(Affix) * 0.7f : GetData()->BodyColor;
}

void AigruliaEnemy::UpdateVisuals()
{
	const UigruliaEnemyData* Look = GetData();
	UpdateShadow();
	FLinearColor Color = Look->BodyColor;
	FRotator SwordRotation(-20.f, 0.f, 0.f);
	const bool bActive = Life == EigruliaEnemyLife::Active;

	if (bActive)
	{
		switch (AttackPhase)
		{
		case EigruliaAttackPhase::Signal:
			Color = SignalColor;
			SwordRotation = FRotator(0.f, 0.f, 0.f);
			break;
		case EigruliaAttackPhase::Windup:
			// Телеграф: помаранчеве світіння і меч занесений назад
			Color = WindupColor;
			SwordRotation = FRotator(45.f, 0.f, 0.f);
			break;
		case EigruliaAttackPhase::Strike:
			Color = StrikeColor;
			SwordRotation = FRotator(-100.f, 0.f, 0.f);
			break;
		case EigruliaAttackPhase::Recover:
			Color = RecoverColor;
			SwordRotation = FRotator(-130.f, 0.f, 0.f);
			break;
		case EigruliaAttackPhase::Special:
		case EigruliaAttackPhase::Ritual:
			Color = RitualColor;
			SwordRotation = FRotator(0.f, 0.f, 0.f);
			break;
		case EigruliaAttackPhase::Emerge:
			Color = RitualColor;
			break;
		case EigruliaAttackPhase::Stunned:
			Color = StunColor;
			SwordRotation = FRotator(-130.f, 0.f, 0.f);
			break;
		default:
			Color = GetRestColor();
			break;
		}
	}
	else
	{
		Color = FLinearColor(0.02f, 0.02f, 0.02f);
	}

	// Розбитий або мертвий: від обладунку лишається низька купа
	// Алебардист: основна атака це укол, тож древко дивиться вперед
	if (bActive && Look->bHasShield && AttackIndex == 0 && AttackPhase == EigruliaAttackPhase::Windup)
	{
		SwordRotation = FRotator(-90.f, 0.f, 0.f);
	}
	const bool bModel = HasModel();
	if (!bModel)
	{
		SwordMesh->SetRelativeScale3D(FVector(0.08f, 0.12f, Look->WeaponLength));
		SwordMesh->SetRelativeLocation(FVector(0.f, 0.f, Look->WeaponLength * 50.f));
	}

	// Щит спереду, коли закривається, і збоку, коли ворог відкритий
	const bool bGuard = IsShieldUp();
	ShieldMesh->SetVisibility(Look->bHasShield && bActive);
	ShieldMesh->SetRelativeScale3D(FVector(0.1f, 0.9f, 1.3f));
	ShieldOffset = bGuard ? FVector(AttackPhase == EigruliaAttackPhase::Strike ? 70.f : 50.f, -14.f, 8.f) : FVector(0.f, -52.f, -10.f);
	ShieldMesh->SetRelativeLocation(ShieldOffset);
	ShieldMesh->SetRelativeRotation(FRotator(0.f, bGuard ? 0.f : -80.f, 0.f));
	if (ShieldMaterial)
	{
		ShieldMaterial->SetVectorParameterValue(ColorParam, ShieldFlash > 0.f ? FLinearColor::White : ShieldColor);
	}

	BodyMesh->SetRelativeScale3D(bActive ? FVector(Look->BodyWidth, Look->BodyWidth, 1.9f) : FVector(1.1f, 1.1f, 0.35f));
	BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, bActive ? 0.f : -78.f));
	CoreMesh->SetVisibility(Life == EigruliaEnemyLife::Broken);
	if (bModel)
	{
		// Колір фази світиться поверх моделі
		if (GlowMaterial)
		{
			GlowMaterial->SetVectorParameterValue(TEXT("Color"), Color);
			GetMesh()->SetOverlayMaterial(bActive && Color != Look->BodyColor ? GlowMaterial.Get() : nullptr);
		}
		return;
	}
	SwordPivot->SetVisibility(bActive, true);
	SwordPivot->SetRelativeRotation(SwordRotation);
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(ColorParam, Color);
	}
}
