#include "igruliaArena.h"
#include "igrulia.h"
#include "igruliaAttributeSet.h"
#include "igruliaFx.h"
#include "igruliaTags.h"
#include "AbilitySystemComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

// ----- Купа лат -----

AigruliaArmorPile::AigruliaArmorPile()
{
	bReplicates = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Flat(TEXT("/Game/LevelPrototyping/Materials/M_FlatCol.M_FlatCol"));
	const FTransform Shapes[] = {
		FTransform(FRotator(8.f, 20.f, 5.f), FVector(0.f, 0.f, 35.f), FVector(1.3f, 1.1f, 0.7f)),
		FTransform(FRotator(25.f, 70.f, 0.f), FVector(45.f, 30.f, 60.f), FVector(0.6f, 0.5f, 0.5f)),
		FTransform(FRotator(-20.f, 140.f, 10.f), FVector(-40.f, 25.f, 65.f), FVector(0.5f, 0.6f, 0.45f)),
		FTransform(FRotator(60.f, 10.f, 0.f), FVector(0.f, -50.f, 60.f), FVector(0.28f, 0.28f, 0.6f)),
		FTransform(FRotator(15.f, 200.f, 20.f), FVector(5.f, 5.f, 95.f), FVector(0.3f, 0.3f, 0.32f)) };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Shapes); ++i)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Part%d"), i));
		Part->SetupAttachment(RootComponent);
		Part->SetStaticMesh(i < 3 ? Cube.Object : Cylinder.Object);
		Part->SetMaterial(0, Flat.Object);
		Part->SetRelativeTransform(Shapes[i]);
		// Удари її бачать, світлу й камері не заважає
		Part->SetCollisionEnabled(i == 0 ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		Part->SetCollisionObjectType(ECC_WorldDynamic);
		Part->SetCollisionResponseToAllChannels(ECR_Block);
		Part->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Part->SetGenerateOverlapEvents(true);
		Parts.Add(Part);
	}

	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
	AttributeSet = CreateDefaultSubobject<UigruliaAttributeSet>(TEXT("AttributeSet"));
}

UAbilitySystemComponent* AigruliaArmorPile::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AigruliaArmorPile::BeginPlay()
{
	Super::BeginPlay();
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		Parts[i]->CreateDynamicMaterialInstance(0)->SetVectorParameterValue(TEXT("Base Color"), FLinearColor(0.13f, 0.12f, 0.14f) * (1.f + 0.3f * i));
	}
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	if (HasAuthority())
	{
		AbilitySystemComponent->AddLooseGameplayTag(igruliaTags::TeamEnemy());
		AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetMaxHealthAttribute(), Health);
		AbilitySystemComponent->SetNumericAttributeBase(UigruliaAttributeSet::GetHealthAttribute(), Health);
		AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UigruliaAttributeSet::GetHealthAttribute())
			.AddUObject(this, &AigruliaArmorPile::OnHealthChanged);
	}
}

void AigruliaArmorPile::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	if (Data.NewValue > 0.f || bBroken)
	{
		return;
	}
	bBroken = true;
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] armour pile BROKEN"));
	AbilitySystemComponent->AddLooseGameplayTag(igruliaTags::StateDead());
	AigruliaFx::Burst(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 50.f), 160.f, FLinearColor(0.9f, 0.6f, 0.3f), 0.35f);
	if (PullBeam.IsValid())
	{
		PullBeam->Destroy();
	}
	SetActorEnableCollision(false);
	SetActorHiddenInGame(true);
	SetLifeSpan(0.5f); // удар, який її розбив, ще рахується
}

void AigruliaArmorPile::ShowPull(const FVector& To, float Duration)
{
	FigruliaFxData Beam;
	Beam.Shape = EigruliaFxShape::Beam;
	Beam.Color = FLinearColor(0.5f, 0.1f, 1.2f);
	Beam.Size = 14.f;
	Beam.Life = Duration;
	Beam.bSteady = true;
	Beam.Start = GetActorLocation() + FVector(0.f, 0.f, 70.f);
	Beam.End = To;
	PullBeam = AigruliaFx::Spawn(GetWorld(), (Beam.Start + Beam.End) * 0.5f, Beam);
}

// ----- Ворота -----

AigruliaGate::AigruliaGate()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetStaticMesh(Cube.Object);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionProfileName(TEXT("BlockAll")); // WorldStatic: закриває і погляд, і заклинання
}

void AigruliaGate::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AigruliaGate, bOpen);
}

void AigruliaGate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Height = GetActorScale3D().Z * 100.f + 10.f;
	if (bOpen && Sunk < Height)
	{
		const float Step = FMath::Min(Height * DeltaSeconds / 2.5f, Height - Sunk);
		Sunk += Step;
		AddActorWorldOffset(FVector(0.f, 0.f, -Step));
	}
}
