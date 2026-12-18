#include "igruliaArrow.h"
#include "igrulia.h"
#include "igruliaDamage.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"

AigruliaArrow::AigruliaArrow()
{
	bReplicates = true;
	SetReplicatingMovement(true);
	InitialLifeSpan = 4.f;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(12.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeScale3D(FVector(0.9f, 0.05f, 0.05f));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->InitialSpeed = Speed;
	Movement->MaxSpeed = Speed;
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
}

void AigruliaArrow::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		Collision->OnComponentBeginOverlap.AddDynamic(this, &AigruliaArrow::OnOverlap);
	}
	Movement->OnProjectileStop.AddDynamic(this, &AigruliaArrow::OnStopped);
}

void AigruliaArrow::OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	UAbilitySystemComponent* Source = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetInstigator());
	UAbilitySystemComponent* Victim = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(OtherActor);
	if (!Source || !Victim || igruliaTags::AreAllies(Source, Victim) || Victim->HasMatchingGameplayTag(igruliaTags::StateDead()))
	{
		return;
	}
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] arrow of %s hits %s for %.0f"), *GetNameSafe(GetInstigator()), *GetNameSafe(OtherActor), Damage);
	igruliaDamage::Hit(Source, Victim, Damage, igruliaTags::DamagePhysical());
	Destroy();
}

void AigruliaArrow::OnStopped(const FHitResult& Hit)
{
	if (!bSticks)
	{
		SetActorHiddenInGame(true);
		SetLifeSpan(0.2f);
		return;
	}
	// Застрягла в стіні
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetLifeSpan(1.5f);
}

AigruliaDarkOrb::AigruliaDarkOrb()
{
	bSticks = false;
	Collision->InitSphereRadius(28.f);
	Movement->InitialSpeed = OrbSpeed;
	Movement->MaxSpeed = OrbSpeed;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FlatMaterial(TEXT("/Game/LevelPrototyping/Materials/M_FlatCol.M_FlatCol"));
	Mesh->SetRelativeScale3D(FVector(0.6f));
	if (SphereMesh.Succeeded())
	{
		Mesh->SetStaticMesh(SphereMesh.Object);
	}
	if (FlatMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, FlatMaterial.Object);
	}
}

void AigruliaDarkOrb::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0))
	{
		Material->SetVectorParameterValue(TEXT("Base Color"), FLinearColor(0.25f, 0.f, 0.6f));
	}
}
