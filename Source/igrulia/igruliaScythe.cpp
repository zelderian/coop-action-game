#include "igruliaScythe.h"
#include "igrulia.h"
#include "igruliaAttributeSet.h"
#include "igruliaBalance.h"
#include "igruliaCharacter.h"
#include "igruliaDamage.h"
#include "igruliaEnemy.h"
#include "igruliaEnemyAnim.h"
#include "igruliaFx.h"
#include "igruliaKael.h"
#include "igruliaPlayerState.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FLinearColor PortalColor(0.45f, 0.05f, 1.f);
	constexpr float MineArmTime = 0.6f;
	constexpr float MineTrigger = 160.f;
}

AigruliaScythe::AigruliaScythe()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(true);
	SetNetUpdateFrequency(60.f);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Flat(TEXT("/Game/LevelPrototyping/Materials/M_FlatCol.M_FlatCol"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Spinner = CreateDefaultSubobject<USceneComponent>(TEXT("Spinner"));
	Spinner->SetupAttachment(Root);

	// Заглушка з простих фігур: Z уздовж держака, лезо вперед по X
	const auto MakePart = [this](const TCHAR* Name, UStaticMesh* Shape, const FVector& Location, const FRotator& Rotation, const FVector& Scale)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Spinner);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetStaticMesh(Shape);
		Part->SetMaterial(0, Flat.Object);
		Part->SetRelativeLocationAndRotation(Location, Rotation);
		Part->SetRelativeScale3D(Scale);
		return Part;
	};
	Handle = MakePart(TEXT("Handle"), CylinderMesh.Object, FVector(0.f, 0.f, 35.f), FRotator::ZeroRotator, FVector(0.05f, 0.05f, 1.7f));
	Blade = MakePart(TEXT("Blade"), CubeMesh.Object, FVector(30.f, 0.f, 114.f), FRotator(-10.f, 0.f, 0.f), FVector(0.62f, 0.03f, 0.16f));
	BladeTip = MakePart(TEXT("BladeTip"), CubeMesh.Object, FVector(72.f, 0.f, 99.f), FRotator(-32.f, 0.f, 0.f), FVector(0.36f, 0.025f, 0.1f));
}

void AigruliaScythe::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AigruliaScythe, State);
}

void AigruliaScythe::BeginPlay()
{
	Super::BeginPlay();
	const auto Paint = [](UStaticMeshComponent* Part, const FLinearColor& Color) -> UMaterialInstanceDynamic*
	{
		if (UMaterialInstanceDynamic* Material = Part->CreateDynamicMaterialInstance(0))
		{
			Material->SetVectorParameterValue(TEXT("Base Color"), Color);
			return Material;
		}
		return nullptr;
	};
	Paint(Handle, FLinearColor(0.05f, 0.03f, 0.03f));
	BladeMaterials.Add(Paint(Blade, FLinearColor(0.35f, 0.05f, 0.5f)));
	BladeMaterials.Add(Paint(BladeTip, FLinearColor(0.35f, 0.05f, 0.5f)));
}

void AigruliaScythe::UpdateGlow()
{
	const AigruliaCharacter* Wielder = GetWielder();
	const UigruliaAttributeSet* Attributes = Wielder ? Wielder->GetAttributeSet() : nullptr;
	if (!Attributes)
	{
		return;
	}
	const float Energy = Attributes->GetMana() / FMath::Max(Attributes->GetMaxMana(), 1.f);
	FLinearColor Color = FMath::Lerp(FLinearColor(0.12f, 0.03f, 0.2f), FLinearColor(0.7f, 0.1f, 1.f), Energy);
	if (Wielder->GetKael()->IsInfused())
	{
		Color = FLinearColor(4.f, 0.3f, 2.2f) * (0.75f + 0.25f * FMath::Sin(GetWorld()->GetTimeSeconds() * 12.f));
	}
	for (UMaterialInstanceDynamic* Material : BladeMaterials)
	{
		if (Material)
		{
			Material->SetVectorParameterValue(TEXT("Base Color"), Color);
		}
	}
}

AigruliaCharacter* AigruliaScythe::GetWielder() const
{
	return Cast<AigruliaCharacter>(GetOwner());
}

void AigruliaScythe::AttachToHand()
{
	// Кожна машина сама чіпляє модель до руки, щоб вона не відставала від анімації.
	// Сам актор при цьому лишається вільним: його положення приходить з сервера
	const AigruliaCharacter* Wielder = GetWielder();
	USkeletalMeshComponent* Model = Wielder ? Wielder->GetMesh() : nullptr;
	if (!Model || Spinner->GetAttachParent() == Model)
	{
		return;
	}
	Spinner->AttachToComponent(Model, FAttachmentTransformRules::KeepRelativeTransform, TEXT("hand_r"));
	Spinner->SetRelativeTransform(UigruliaEnemyAnim::GetGripFrame(Model, true));
}

void AigruliaScythe::OnRep_State()
{
	if (IsInHand())
	{
		AttachToHand();
	}
	else if (Spinner->GetAttachParent() != Root)
	{
		Spinner->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform);
	}
	if (!IsInHand())
	{
		Spinner->SetRelativeTransform(FTransform::Identity);
	}
}

void AigruliaScythe::Throw(const FVector& AimPoint)
{
	const AigruliaCharacter* Wielder = GetWielder();
	if (!Wielder || !IsInHand())
	{
		return;
	}
	const FVector From = Wielder->GetActorLocation() + FVector(0.f, 0.f, 40.f);
	Direction = (AimPoint - From).GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		Direction = Wielder->GetActorForwardVector();
	}
	SetActorLocationAndRotation(From, FRotator(0.f, Direction.Rotation().Yaw, 0.f));
	State = EigruliaScytheState::Flying;
	Travelled = 0.f;
	AwayTime = 0.f;
	StuckTarget.Reset();
	Pierced.Reset();
	OnRep_State();
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s throws scythe"), *Wielder->GetName());
}

void AigruliaScythe::ReturnToHand()
{
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	State = EigruliaScytheState::InHand;
	StuckTarget.Reset();
	OnRep_State();
}

void AigruliaScythe::Recall()
{
	AigruliaCharacter* Wielder = GetWielder();
	if (!Wielder || IsInHand())
	{
		return;
	}
	AigruliaFx::Burst(GetWorld(), GetActorLocation(), 90.f, PortalColor);
	AigruliaFx::Burst(GetWorld(), Wielder->GetActorLocation() + Wielder->GetActorForwardVector() * 40.f, 60.f, PortalColor);
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s recalls scythe"), *Wielder->GetName());

	// Лезо виривається з тіла
	if (State == EigruliaScytheState::Stuck && StuckTarget.IsValid())
	{
		igruliaDamage::Hit(Wielder->GetAbilitySystemComponent(), UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(StuckTarget.Get()),
			UigruliaBalance::Get().RecallDamage, igruliaTags::DamagePhysical());

		// Звичайного ворога притягує до Каэля по низькій дузі
		AigruliaEnemy* Enemy = Cast<AigruliaEnemy>(StuckTarget.Get());
		const FVector ToHero = Enemy ? Wielder->GetActorLocation() - Enemy->GetActorLocation() : FVector::ZeroVector;
		if (Enemy && Enemy->CanFight() && !Enemy->IsElite() && !Enemy->IsLeaping() && ToHero.Size() < UigruliaBalance::Get().PullDistance)
		{
			constexpr float AirTime = 0.5f;
			const FVector Pull = ToHero.GetSafeNormal2D() * FMath::Max(ToHero.Size2D() - 160.f, 0.f) / AirTime;
			Enemy->Stun(AirTime + 0.6f);
			Enemy->LaunchCharacter(FVector(Pull.X, Pull.Y, ToHero.Z / AirTime + 490.f * AirTime), true, true);
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] scythe PULLS %s"), *Enemy->GetName());
		}
	}
	ReturnToHand();
}

void AigruliaScythe::StickTo(AActor* Target, const FVector& Location)
{
	State = EigruliaScytheState::Stuck;
	StuckTarget = Target;
	bInTarget = Target != nullptr;
	bMineReady = !bInTarget;
	StuckTime = 0.f;
	SetActorLocationAndRotation(Location, FRotator(-160.f, Direction.Rotation().Yaw, 0.f)); // лезом униз
	if (Target)
	{
		AttachToActor(Target, FAttachmentTransformRules::KeepWorldTransform);
	}
	OnRep_State();
}

void AigruliaScythe::DropToGround(bool bAsMine)
{
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	FHitResult Floor;
	const FVector From = GetActorLocation() + FVector(0.f, 0.f, 20.f);
	if (GetWorld()->LineTraceSingleByObjectType(Floor, From, From - FVector(0.f, 0.f, 3000.f), FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		StickTo(nullptr, Floor.ImpactPoint + FVector(0.f, 0.f, 95.f));
		bMineReady = bAsMine;
	}
	else
	{
		ReturnToHand(); // упала за межі світу
	}
}

void AigruliaScythe::TickFlight(float DeltaSeconds)
{
	AigruliaCharacter* Wielder = GetWielder();
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	const FVector Start = GetActorLocation();
	const FVector End = Start + Direction * Balance.ThrowSpeed * DeltaSeconds;

	FHitResult Wall;
	const bool bWall = GetWorld()->LineTraceSingleByObjectType(Wall, Start, End + Direction * 30.f, FCollisionObjectQueryParams(ECC_WorldStatic));
	const FVector Stop = bWall ? Wall.ImpactPoint : End;

	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ScytheFlight), false, this);
	Params.AddIgnoredActor(Wielder);
	GetWorld()->SweepMultiByChannel(Hits, Start, Stop, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(40.f), Params,
		FCollisionResponseParams(ECR_Overlap));
	for (const FHitResult& Hit : Hits)
	{
		AActor* Victim = Hit.GetActor();
		UAbilitySystemComponent* Target = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Victim);
		if (!Target || Target->HasMatchingGameplayTag(igruliaTags::StateDead()) || igruliaTags::AreAllies(Wielder->GetAbilitySystemComponent(), Target))
		{
			continue; // крізь своїх пролітає
		}
		if (Pierced.Contains(Victim))
		{
			continue;
		}
		const AigruliaPlayerState* Player = Wielder->GetPlayerState<AigruliaPlayerState>();
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] scythe hits %s"), *Victim->GetName());
		Pierced.Add(Victim);
		const bool bPierce = Wielder->GetKael()->IsInfused();
		if (!bPierce)
		{
			StickTo(Victim, Victim->GetActorLocation() - Direction * 30.f + FVector(0.f, 0.f, 70.f));
		}
		if (igruliaDamage::Hit(Wielder->GetAbilitySystemComponent(), Target, Balance.ThrowDamage * (Player ? Player->GetSkillScale() : 1.f), igruliaTags::DamagePhysical()))
		{
			Wielder->GetKael()->AddEnergy(Balance.EnergyPerThrowHit);
		}
		if (!bPierce)
		{
			return;
		}
	}

	Travelled += FVector::Dist(Start, Stop);
	SetActorLocation(Stop);
	if (bWall || Travelled >= Balance.ThrowRange)
	{
		if (!bWall || Wall.ImpactNormal.Z < 0.6f)
		{
			SetActorLocation(Stop - Direction * 60.f); // від стіни відскакує на підлогу
		}
		DropToGround(true);
	}
}

void AigruliaScythe::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateGlow();

	if (IsInHand())
	{
		AttachToHand();
	}
	else if (IsFlying())
	{
		Spinner->AddLocalRotation(FRotator(-1400.f * DeltaSeconds, 0.f, 0.f));
	}

	// ----- Далі тільки сервер -----
	AigruliaCharacter* Wielder = GetWielder();
	if (!HasAuthority() || !Wielder || IsInHand())
	{
		return;
	}
	if (!Wielder->IsAlive())
	{
		ReturnToHand();
		return;
	}
	if (IsFlying())
	{
		TickFlight(DeltaSeconds);
		return;
	}

	const UigruliaBalance& Balance = UigruliaBalance::Get();
	AwayTime += DeltaSeconds;
	StuckTime += DeltaSeconds;
	if (AwayTime > Balance.ScytheMaxTime || FVector::Dist(GetActorLocation(), Wielder->GetActorLocation()) > Balance.ScytheMaxDistance)
	{
		Recall();
		return;
	}

	// Ціль загинула або розсипалась: коса падає на землю. Міною стає тільки після кидка в землю
	if (bInTarget)
	{
		const AigruliaEnemy* Enemy = Cast<AigruliaEnemy>(StuckTarget.Get());
		if (!StuckTarget.IsValid() || (Enemy && !Enemy->CanFight()))
		{
			DropToGround(false);
		}
		return;
	}

	// Міна: ворог підійшов до коси в землі. Спрацьовує один раз за кидок
	if (bMineReady && StuckTime > MineArmTime)
	{
		for (TActorIterator<AigruliaEnemy> It(GetWorld()); It; ++It)
		{
			if (It->CanFight() && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < MineTrigger)
			{
				bMineReady = false;
				const AigruliaPlayerState* Player = Wielder->GetPlayerState<AigruliaPlayerState>();
				AigruliaFx::Burst(GetWorld(), GetActorLocation(), Balance.MineRadius, PortalColor);
				UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] scythe MINE explodes"));
				const int32 Hits = igruliaDamage::Explode(this, Wielder->GetAbilitySystemComponent(), GetActorLocation(), Balance.MineRadius,
					Balance.MineDamage * (Player ? Player->GetSkillScale() : 1.f), igruliaTags::DamagePhysical());
				Wielder->GetKael()->AddEnergy(Balance.EnergyPerHit * Hits);
				break;
			}
		}
	}
}
