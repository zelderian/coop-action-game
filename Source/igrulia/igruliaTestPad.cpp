#include "igruliaTestPad.h"
#include "igruliaCharacter.h"
#include "igruliaEnemyData.h"
#include "igruliaGameMode.h"
#include "igruliaPlayerState.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

AigruliaTestPad::AigruliaTestPad()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetWorldScale3D(FVector(2.f, 2.f, 0.1f));
	if (CylinderMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CylinderMesh.Object);
	}

	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	Trigger->SetupAttachment(Mesh);
	Trigger->SetUsingAbsoluteScale(true);
	Trigger->SetBoxExtent(FVector(70.f, 70.f, 100.f));
	Trigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Trigger->SetCanEverAffectNavigation(false);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Mesh);
	Label->SetUsingAbsoluteScale(true);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 2200.f)); // масштаб плити по Z = 0.1
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(45.f);
}

void AigruliaTestPad::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Label->SetText(FText::FromString(LabelText));
}

void AigruliaTestPad::BeginPlay()
{
	Super::BeginPlay();
	Label->SetText(FText::FromString(LabelText));
	if (HasAuthority())
	{
		Trigger->OnComponentBeginOverlap.AddDynamic(this, &AigruliaTestPad::OnTriggerOverlap);
	}
}

void AigruliaTestPad::OnTriggerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const AigruliaCharacter* Player = Cast<AigruliaCharacter>(OtherActor);
	AigruliaGameMode* GameMode = GetWorld()->GetAuthGameMode<AigruliaGameMode>();
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Player || !Player->IsAlive() || !GameMode || Now - LastUseTime < Cooldown)
	{
		return;
	}
	LastUseTime = Now;

	switch (Action)
	{
	case EigruliaPadAction::SpawnEnemies:
		if (Squad.Num() > 0)
		{
			GameMode->SpawnSquadAt(SpawnLocation, FRotator(0.f, SpawnYaw, 0.f), ObjectPtrDecay(Squad));
		}
		else
		{
			GameMode->SpawnEnemiesAt(SpawnLocation, FRotator(0.f, SpawnYaw, 0.f), EnemyCount, EnemyData);
		}
		break;

	case EigruliaPadAction::BecomeKael:
	case EigruliaPadAction::BecomeNaomi:
		Player->GetPlayerState<AigruliaPlayerState>()->SetHero(Action == EigruliaPadAction::BecomeKael ? EigruliaHero::Kael : EigruliaHero::Naomi);
		break;

	case EigruliaPadAction::GiveReward:
		Player->GetPlayerState<AigruliaPlayerState>()->AddXp(100);
		Player->GetPlayerState<AigruliaPlayerState>()->QueueEchoOffer(static_cast<EigruliaAffix>(FMath::RandRange(1, 3)));
		break;

	case EigruliaPadAction::StartRun:
		GameMode->StartNewRun();
		break;

	case EigruliaPadAction::GoToBoss:
		GameMode->TravelTo(TEXT("/Game/Maps/Lvl_ThroneHall"));
		break;

	case EigruliaPadAction::LearnPowers:
		Player->GetPlayerState<AigruliaPlayerState>()->Absorb(EigruliaAbsorb::DarkWave);
		Player->GetPlayerState<AigruliaPlayerState>()->Absorb(EigruliaAbsorb::Shadow);
		break;

	case EigruliaPadAction::ClearEnemies:
		GameMode->DebugClearEnemies();
		break;

	case EigruliaPadAction::HealTeam:
		GameMode->DebugReviveAll();
		for (TActorIterator<AigruliaCharacter> It(GetWorld()); It; ++It)
		{
			AigruliaPlayerState* State = It->GetPlayerState<AigruliaPlayerState>();
			if (State && It->IsAlive())
			{
				State->RestoreFullHealth();
			}
		}
		break;
	}
}
