#include "igruliaFx.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	UStaticMesh* LoadShape(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Name, Name));
	}
}

AigruliaFx::AigruliaFx()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glow(TEXT("/Game/Enemies/M_EnemyGlow.M_EnemyGlow"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetStaticMesh(SphereMesh.Object);
	Mesh->SetMaterial(0, Glow.Object);
}

void AigruliaFx::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AigruliaFx, Data, COND_InitialOnly);
}

AigruliaFx* AigruliaFx::Spawn(UWorld* World, const FVector& Location, const FigruliaFxData& InData)
{
	AigruliaFx* Fx = World->SpawnActorDeferred<AigruliaFx>(StaticClass(), FTransform(Location), nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Fx)
	{
		Fx->Data = InData;
		Fx->FinishSpawning(FTransform(Location));
		Fx->SetLifeSpan(InData.Life + 0.2f); // запас, щоб клієнт встиг побачити
	}
	return Fx;
}

void AigruliaFx::Burst(UWorld* World, const FVector& Location, float Radius, const FLinearColor& Color, float Life)
{
	FigruliaFxData Data;
	Data.Size = Radius;
	Data.Color = Color;
	Data.Life = Life;
	Spawn(World, Location, Data);
}

void AigruliaFx::Beam(UWorld* World, const FVector& From, const FVector& To, const FLinearColor& Color, float Width, float Life)
{
	FigruliaFxData Data;
	Data.Shape = EigruliaFxShape::Beam;
	Data.Start = From;
	Data.End = To;
	Data.Size = Width;
	Data.Color = Color;
	Data.Life = Life;
	Spawn(World, From, Data);
}

void AigruliaFx::BeginPlay()
{
	Super::BeginPlay();
	if (Data.Shape == EigruliaFxShape::Beam)
	{
		Mesh->SetStaticMesh(LoadShape(TEXT("Cube")));
		Mesh->SetWorldLocationAndRotation((Data.Start + Data.End) * 0.5f, (Data.End - Data.Start).Rotation());
		Mesh->SetWorldScale3D(FVector(FVector::Dist(Data.Start, Data.End) / 100.f, Data.Size / 100.f, Data.Size / 100.f));
	}
	else if (Data.Shape != EigruliaFxShape::Sphere)
	{
		Mesh->SetStaticMesh(LoadShape(TEXT("Cylinder")));
	}
	Material = Mesh->CreateDynamicMaterialInstance(0);
	Tick(0.f);
}

void AigruliaFx::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Alpha = FMath::Clamp(Age / FMath::Max(Data.Life, 0.01f), 0.f, 1.f);
	const float Radius = Data.Size * (Data.bSteady ? 1.f : FMath::InterpEaseOut(0.35f, 1.f, Alpha, 3.f));
	switch (Data.Shape)
	{
	case EigruliaFxShape::Beam:
		break;
	case EigruliaFxShape::Column:
		Mesh->SetWorldScale3D(FVector(Radius / 50.f, Radius / 50.f, 4.f));
		break;
	case EigruliaFxShape::Ring:
		Mesh->SetWorldScale3D(FVector(Radius / 50.f, Radius / 50.f, 0.05f));
		break;
	default:
		Mesh->SetWorldScale3D(FVector(Radius / 50.f));
		break;
	}
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), Data.Color * (Data.bSteady ? 1.f : 3.f * (1.f - Alpha)));
	}
	if (Alpha >= 1.f)
	{
		SetActorHiddenInGame(true);
	}
}
