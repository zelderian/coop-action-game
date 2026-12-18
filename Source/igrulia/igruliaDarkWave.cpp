#include "igruliaDarkWave.h"
#include "igrulia.h"
#include "igruliaDamage.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AigruliaDarkWave::AigruliaDarkWave()
{
	bReplicates = true;
	SetReplicatingMovement(true);

	// Маленький корінь зупиняється об стіни, а лезо торкається гравців
	Root = CreateDefaultSubobject<USphereComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Root->InitSphereRadius(20.f);
	Root->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Root->SetCollisionObjectType(ECC_WorldDynamic);
	Root->SetCollisionResponseToAllChannels(ECR_Ignore);
	Root->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);

	Blade = CreateDefaultSubobject<UBoxComponent>(TEXT("Blade"));
	Blade->SetupAttachment(Root);
	Blade->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Blade->SetCollisionObjectType(ECC_WorldDynamic);
	Blade->SetCollisionResponseToAllChannels(ECR_Ignore);
	Blade->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Flat(TEXT("/Game/LevelPrototyping/Materials/M_FlatCol.M_FlatCol"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Blade);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetStaticMesh(CubeMesh.Object);
	Mesh->SetMaterial(0, Flat.Object);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->InitialSpeed = Speed;
	Movement->MaxSpeed = Speed;
	Movement->ProjectileGravityScale = 0.f;
}

void AigruliaDarkWave::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AigruliaDarkWave, bWide, COND_InitialOnly);
}

void AigruliaDarkWave::Launch(APawn* Caster, float InDamage, float Range, bool bInWide)
{
	const FVector Forward = Caster->GetActorForwardVector();
	// Корінь летить на висоті пояса: низькі сходинки його не зупиняють
	const FTransform Transform(Forward.Rotation(), Caster->GetActorLocation() + Forward * 70.f);
	AigruliaDarkWave* Wave = Caster->GetWorld()->SpawnActorDeferred<AigruliaDarkWave>(StaticClass(), Transform, Caster, Caster,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Wave)
	{
		Wave->Damage = InDamage;
		Wave->bWide = bInWide;
		Wave->InitialLifeSpan = Range / Speed;
		Wave->FinishSpawning(Transform);
	}
}

void AigruliaDarkWave::BeginPlay()
{
	const FVector Half = bWide ? FVector(35.f, GetWidth(true) * 0.5f, 26.f) : FVector(45.f, GetWidth(false) * 0.5f, 125.f);
	Blade->SetRelativeLocation(FVector(0.f, 0.f, Half.Z - 94.f));
	Mesh->SetRelativeScale3D(FVector(Half.X / 120.f, bWide ? Half.Y / 50.f : 0.35f, Half.Z / 50.f));
	if (UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0))
	{
		Material->SetVectorParameterValue(TEXT("Base Color"), FLinearColor(0.12f, 0.f, 0.35f));
	}
	if (HasAuthority())
	{
		Blade->OnComponentBeginOverlap.AddDynamic(this, &AigruliaDarkWave::OnOverlap);
	}
	Movement->OnProjectileStop.AddDynamic(this, &AigruliaDarkWave::OnStopped);
	Super::BeginPlay();
	Blade->SetBoxExtent(Half); // після підписки: інакше гравець упритул не отримає удару
}

void AigruliaDarkWave::OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == GetInstigator() || Struck.Contains(OtherActor))
	{
		return;
	}
	Struck.Add(OtherActor);
	if (igruliaDamage::Hit(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetInstigator()),
		UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(OtherActor), Damage, igruliaTags::DamagePhysical()))
	{
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] dark wave%s hits %s for %.0f"), bWide ? TEXT(" (wide)") : TEXT(""), *OtherActor->GetName(), Damage);
	}
}

void AigruliaDarkWave::OnStopped(const FHitResult& Hit)
{
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	SetLifeSpan(0.2f);
}
