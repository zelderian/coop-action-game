#include "igruliaSpell.h"
#include "igrulia.h"
#include "igruliaDamage.h"
#include "igruliaFx.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

// ----- Снаряд -----

AigruliaSpellBolt::AigruliaSpellBolt()
{
	bReplicates = true;
	SetReplicatingMovement(true);

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(20.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Flat(TEXT("/Game/LevelPrototyping/Materials/M_FlatCol.M_FlatCol"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetStaticMesh(SphereMesh.Object);
	Mesh->SetMaterial(0, Flat.Object);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
	Movement->InitialSpeed = 1800.f;
}

void AigruliaSpellBolt::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AigruliaSpellBolt, Color, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AigruliaSpellBolt, bSpike, COND_InitialOnly);
}

void AigruliaSpellBolt::Launch(APawn* Caster, const FVector& From, const FVector& Direction, const FigruliaSpell& InSpell, float InDamage)
{
	const FTransform Transform(Direction.Rotation(), From);
	AigruliaSpellBolt* Bolt = Caster->GetWorld()->SpawnActorDeferred<AigruliaSpellBolt>(StaticClass(), Transform, Caster, Caster,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Bolt)
	{
		Bolt->Spell = InSpell;
		Bolt->Damage = InDamage;
		Bolt->Color = InSpell.Color;
		Bolt->bSpike = InSpell.Radius <= 0.f;
		Bolt->Movement->InitialSpeed = InSpell.Speed;
		Bolt->Movement->MaxSpeed = InSpell.Speed;
		Bolt->InitialLifeSpan = InSpell.Range / FMath::Max(InSpell.Speed, 1.f);
		Bolt->FinishSpawning(Transform);
	}
}

void AigruliaSpellBolt::BeginPlay()
{
	Mesh->SetRelativeScale3D(bSpike ? FVector(0.9f, 0.14f, 0.14f) : FVector(0.45f));
	if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0))
	{
		Material->SetVectorParameterValue(TEXT("Base Color"), Color);
	}
	if (HasAuthority())
	{
		Collision->OnComponentBeginOverlap.AddDynamic(this, &AigruliaSpellBolt::OnOverlap);
	}
	Movement->OnProjectileStop.AddDynamic(this, &AigruliaSpellBolt::OnStopped);
	Super::BeginPlay();
}

void AigruliaSpellBolt::OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	UAbilitySystemComponent* Source = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetInstigator());
	const UAbilitySystemComponent* Target = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(OtherActor);
	if (!Target || OtherActor == GetInstigator() || igruliaTags::AreAllies(Source, Target) || Target->HasMatchingGameplayTag(igruliaTags::StateDead()))
	{
		return;
	}
	Burst(OtherActor);
}

void AigruliaSpellBolt::OnStopped(const FHitResult& Hit)
{
	SetActorHiddenInGame(true);
	if (HasAuthority())
	{
		Burst(nullptr);
	}
}

void AigruliaSpellBolt::Burst(AActor* Direct)
{
	if (bDone)
	{
		return;
	}
	bDone = true;
	UAbilitySystemComponent* Source = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetInstigator());
	if (Direct)
	{
		igruliaDamage::Hit(Source, UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Direct), Damage, Spell.Element, Spell.Status);
	}
	if (Spell.Radius > 0.f)
	{
		igruliaDamage::Explode(this, Source, GetActorLocation(), Spell.Radius, Damage, Spell.Element, Spell.Status, Direct);
	}
	AigruliaFx::Burst(GetWorld(), GetActorLocation(), Spell.Radius > 0.f ? Spell.Radius : 50.f, Spell.Color);
	SetActorEnableCollision(false);
	SetActorHiddenInGame(true);
	SetLifeSpan(0.2f);
}

// ----- Зона -----

AigruliaSpellZone::AigruliaSpellZone()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AigruliaSpellZone::Launch(APawn* Caster, const FVector& Location, const FigruliaSpell& InSpell, float InDamage)
{
	FActorSpawnParameters Params;
	Params.Owner = Caster;
	Params.Instigator = Caster;
	AigruliaSpellZone* Zone = Caster->GetWorld()->SpawnActor<AigruliaSpellZone>(Location, FRotator::ZeroRotator, Params);
	if (Zone)
	{
		Zone->Spell = InSpell;
		Zone->Damage = InDamage;

		FigruliaFxData Ring;
		Ring.Shape = EigruliaFxShape::Ring;
		Ring.Size = InSpell.Radius;
		Ring.Color = InSpell.Color;
		Ring.Life = InSpell.Duration;
		Ring.bSteady = true;
		AigruliaFx::Spawn(Caster->GetWorld(), Location + FVector(0.f, 0.f, 4.f), Ring);
		if (InSpell.Kind == EigruliaSpellKind::Storm)
		{
			Ring.Shape = EigruliaFxShape::Column;
			Ring.Color = InSpell.Color * 0.35f;
			AigruliaFx::Spawn(Caster->GetWorld(), Location + FVector(0.f, 0.f, 200.f), Ring);
		}
	}
}

void AigruliaSpellZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UAbilitySystemComponent* Source = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetInstigator());
	if (!Source)
	{
		Destroy();
		return;
	}
	Age += DeltaSeconds;

	if (Spell.Kind == EigruliaSpellKind::Pillar)
	{
		if (Age >= Spell.Duration)
		{
			FigruliaFxData Column;
			Column.Shape = EigruliaFxShape::Column;
			Column.Size = Spell.Radius;
			Column.Color = Spell.Color;
			Column.Life = 0.5f;
			AigruliaFx::Spawn(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 200.f), Column);
			igruliaDamage::Explode(this, Source, GetActorLocation() + FVector(0.f, 0.f, 60.f), Spell.Radius, Damage, Spell.Element, Spell.Status);
			Destroy();
		}
		return;
	}

	// Шторм: шкода й уповільнення кожні пів секунди, після двох секунд усередині замороження
	if (Age >= NextTick)
	{
		NextTick += 0.5f;
		const FVector Center = GetActorLocation() + FVector(0.f, 0.f, 60.f);
		igruliaDamage::Explode(this, Source, Center, Spell.Radius, Damage, Spell.Element, Spell.Status);

		TArray<FOverlapResult> Found;
		GetWorld()->OverlapMultiByChannel(Found, Center, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Spell.Radius));
		TSet<AActor*> Inside;
		for (const FOverlapResult& Result : Found)
		{
			Inside.Add(Result.GetActor());
		}
		for (AActor* Victim : Inside)
		{
			UigruliaStatusComponent* Status = Victim ? Victim->FindComponentByClass<UigruliaStatusComponent>() : nullptr;
			if (Status && !igruliaTags::AreAllies(Source, UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Victim)))
			{
				float& Time = Exposure.FindOrAdd(Victim);
				Time += 0.5f;
				if (Time >= 2.f)
				{
					Time = -2.f; // не заморожує без кінця
					Status->Add(EigruliaStatus::Freeze, Source);
				}
			}
		}
	}
	if (Age >= Spell.Duration)
	{
		Destroy();
	}
}
