#include "igruliaLantern.h"
#include "igrulia.h"
#include "igruliaBalance.h"
#include "igruliaCharacter.h"
#include "igruliaFx.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AigruliaLantern::AigruliaLantern()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(TEXT("/Game/Enemies/M_EnemyGlow.M_EnemyGlow"));

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	const auto Part = [this](const TCHAR* Name, UStaticMesh* Shape, const FVector& Scale, float Z)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetStaticMesh(Shape);
		Mesh->SetRelativeLocation(FVector(0.f, 0.f, Z));
		Mesh->SetRelativeScale3D(Scale);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetCastShadow(false);
		return Mesh;
	};
	Body = Part(TEXT("Body"), Cylinder.Object, FVector(0.3f, 0.3f, 0.14f), 7.f);
	Flame = Part(TEXT("Flame"), Sphere.Object, FVector(0.2f, 0.2f, 0.32f), 28.f);
	Flame->SetMaterial(0, Glow.Object);
	Circle = Part(TEXT("Circle"), Cylinder.Object, FVector(1.f, 1.f, 0.02f), 2.f);
	Circle->SetMaterial(0, Glow.Object);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	Light->SetLightColor(FLinearColor(1.f, 0.62f, 0.25f));
	Light->SetCastShadows(false);
}

void AigruliaLantern::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AigruliaLantern, Carrier);
	DOREPLIFETIME(AigruliaLantern, bDelivered);
}

void AigruliaLantern::BeginPlay()
{
	Super::BeginPlay();
	const float Radius = UigruliaBalance::Get().LanternRadius;
	Light->SetAttenuationRadius(Radius * 1.8f);
	Light->SetIntensity(20000.f);
	Circle->SetRelativeScale3D(FVector(Radius / 50.f, Radius / 50.f, 0.02f));
	Flame->CreateDynamicMaterialInstance(0)->SetVectorParameterValue(TEXT("Color"), FLinearColor(12.f, 6.f, 1.5f));
	Circle->CreateDynamicMaterialInstance(0)->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.1f, 0.05f, 0.01f));
}

AigruliaLantern* AigruliaLantern::Find(const UWorld* World)
{
	const TActorIterator<AigruliaLantern> It(World);
	return It ? *It : nullptr;
}

bool AigruliaLantern::IsLit(const UWorld* World, const FVector& Location)
{
	const AigruliaLantern* Lantern = Find(World);
	if (!Lantern)
	{
		return false;
	}
	const FVector Source = Lantern->Light->GetComponentLocation();
	return FVector::Dist2D(Source, Location) < UigruliaBalance::Get().LanternRadius && FMath::Abs(Source.Z - Location.Z) < 500.f
		&& !World->LineTraceTestByObjectType(Source, Location, FCollisionObjectQueryParams(ECC_WorldStatic));
}

bool AigruliaLantern::IsInReach(const AigruliaCharacter* Hero) const
{
	return !Carrier && !bDelivered && Hero && FVector::Dist(Hero->GetActorLocation(), GetActorLocation()) < 220.f;
}

bool AigruliaLantern::TryPickUp(AigruliaCharacter* Hero)
{
	if (!IsInReach(Hero) || !Hero->CanAct() || Hero->IsAttackActive())
	{
		return false;
	}
	Carrier = Hero;
	Hero->SetCarrying(true);
	AttachToActor(Hero, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	SetActorRelativeLocation(FVector(30.f, 48.f, 15.f));
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s TAKES the lantern"), *Hero->GetName());
	return true;
}

void AigruliaLantern::Drop()
{
	const AigruliaCharacter* Hero = Carrier;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	if (Carrier)
	{
		Carrier->SetCarrying(false);
	}
	Carrier = nullptr;

	// На підлогу під ногами, навіть якщо впустили в стрибку
	const FVector From = Hero ? Hero->GetActorLocation() : GetActorLocation();
	FHitResult Floor;
	const bool bFloor = GetWorld()->LineTraceSingleByObjectType(Floor, From, From - FVector(0.f, 0.f, 5000.f), FCollisionObjectQueryParams(ECC_WorldStatic));
	SetActorLocationAndRotation(bFloor ? Floor.ImpactPoint : From, FRotator::ZeroRotator);
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] lantern DROPPED at %s"), *GetActorLocation().ToCompactString());
}

void AigruliaLantern::MoveTo(const FVector& Place)
{
	if (Carrier)
	{
		Drop();
	}
	AigruliaFx::Beam(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 30.f), Place + FVector(0.f, 0.f, 30.f), FLinearColor(1.f, 0.5f, 0.1f), 10.f, 0.5f);
	SetActorLocation(Place);
	Drop(); // рівно на підлогу
}

void AigruliaLantern::Deliver(const FVector& Place)
{
	if (Carrier)
	{
		Drop();
	}
	bDelivered = true;
	SetActorLocation(Place);
}

void AigruliaLantern::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Межа світла лежить на підлозі, а не висить біля рук
	const float Feet = Carrier ? GetActorLocation().Z - Carrier->GetActorLocation().Z + Carrier->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f;
	Circle->SetRelativeLocation(FVector(0.f, 0.f, 2.f - Feet));

	// Несучий у нокауті, загинув або вийшов з гри
	if (HasAuthority() && (Carrier ? !Carrier->IsAlive() || Carrier->IsActorBeingDestroyed() : GetAttachParentActor() != nullptr))
	{
		Drop();
	}
}
