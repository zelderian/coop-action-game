#include "igruliaDummy.h"
#include "igrulia.h"
#include "igruliaAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

AigruliaDummy::AigruliaDummy()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);

	// Стандартний циліндр рушія, щоб не потрібні були власні ассети
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
	}
	Mesh->SetRelativeScale3D(FVector(1.f, 1.f, 2.f));

	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	AttributeSet = CreateDefaultSubobject<UigruliaAttributeSet>(TEXT("AttributeSet"));
}

UAbilitySystemComponent* AigruliaDummy::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AigruliaDummy::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AigruliaDummy, bDead);
}

void AigruliaDummy::BeginPlay()
{
	Super::BeginPlay();

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);

		if (HasAuthority())
		{
			AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(
				UigruliaAttributeSet::GetHealthAttribute()).AddUObject(this, &AigruliaDummy::OnHealthChanged);
		}
	}
}

void AigruliaDummy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

#if ENABLE_DRAW_DEBUG
	// Підпис HP над манекеном 
	if (AttributeSet && GetNetMode() != NM_DedicatedServer)
	{
		const FString Text = bDead
			? FString(TEXT("DEAD"))
			: FString::Printf(TEXT("HP %.0f / %.0f"), AttributeSet->GetHealth(), AttributeSet->GetMaxHealth());
		DrawDebugString(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 150.f), Text,
			nullptr, FColor::White, 0.f, true);
	}
#endif
}

void AigruliaDummy::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s Health %.0f -> %.0f"),
		*GetName(), Data.OldValue, Data.NewValue);
	if (Data.NewValue <= 0.f && !bDead)
	{
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s DIED"), *GetName());
		bDead = true;
		OnRep_Dead(); // на сервері OnRep не викликається сам

		AbilitySystemComponent->AddLooseGameplayTag(FGameplayTag::RequestGameplayTag(FName("State.Dead")));
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &AigruliaDummy::Respawn, RespawnDelay, false);
	}
}

void AigruliaDummy::Respawn()
{
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s RESPAWNED"), *GetName());
	bDead = false;
	AbilitySystemComponent->RemoveLooseGameplayTag(FGameplayTag::RequestGameplayTag(FName("State.Dead")));
	AbilitySystemComponent->SetNumericAttributeBase(
		UigruliaAttributeSet::GetHealthAttribute(), AttributeSet->GetMaxHealth());
	OnRep_Dead();
}

void AigruliaDummy::OnRep_Dead()
{
	UE_LOG(Logigrulia, Log, TEXT("[TEST][%s] %s dead=%d (OnRep_Dead)"),
		HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"), *GetName(), bDead ? 1 : 0);
	// Мертвий манекен зникає й не приймає удари
	Mesh->SetVisibility(!bDead);
	Mesh->SetCollisionEnabled(bDead ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
}
