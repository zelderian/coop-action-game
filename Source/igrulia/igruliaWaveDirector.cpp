#include "igruliaWaveDirector.h"
#include "igrulia.h"
#include "igruliaArena.h"
#include "igruliaCharacter.h"
#include "igruliaEnemy.h"
#include "igruliaEnemyData.h"
#include "igruliaFx.h"
#include "igruliaLantern.h"
#include "igruliaGameMode.h"
#include "igruliaGameState.h"
#include "igruliaPlayerState.h"
#include "igruliaAttributeSet.h"
#include "igruliaRun.h"
#include "AbilitySystemComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"

AigruliaWaveDirector::AigruliaWaveDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AigruliaWaveDirector::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AigruliaWaveDirector, HoldRadius);
	DOREPLIFETIME(AigruliaWaveDirector, Goal);
	DOREPLIFETIME(AigruliaWaveDirector, Lantern);
	DOREPLIFETIME(AigruliaWaveDirector, NextMap);
	DOREPLIFETIME(AigruliaWaveDirector, PortalLocation);
	DOREPLIFETIME(AigruliaWaveDirector, State);
	DOREPLIFETIME(AigruliaWaveDirector, Progress);
	DOREPLIFETIME(AigruliaWaveDirector, Wave);
	DOREPLIFETIME(AigruliaWaveDirector, bHeld);
	DOREPLIFETIME(AigruliaWaveDirector, bGateOpen);
	DOREPLIFETIME(AigruliaWaveDirector, GuardLocation);
}

void AigruliaWaveDirector::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && Goal == EigruliaGoal::Carry)
	{
		Lantern = GetWorld()->SpawnActor<AigruliaLantern>(ItemLocation, FRotator::ZeroRotator);
	}
	if (HasAuthority() && (Goal == EigruliaGoal::HoldPoint || Goal == EigruliaGoal::Carry))
	{
		// Межа точки видна весь час
		FigruliaFxData Ring;
		Ring.Shape = EigruliaFxShape::Ring;
		Ring.Size = HoldRadius;
		Ring.Color = FLinearColor(0.25f, 0.2f, 0.02f);
		Ring.Life = 100000.f;
		Ring.bSteady = true;
		AigruliaFx::Spawn(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 3.f), Ring);
	}
}

int32 AigruliaWaveDirector::CountAlive(const UigruliaEnemyData* Data) const
{
	int32 Count = 0;
	for (TActorIterator<AigruliaEnemy> It(GetWorld()); It; ++It)
	{
		Count += !It->IsDead() && (!Data || It->GetData() == Data);
	}
	return Count;
}

void AigruliaWaveDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || !GetWorld()->GetGameState())
	{
		return;
	}
	if (State == EigruliaYardState::Cleared)
	{
		TravelDelay -= DeltaSeconds;
		if (TravelDelay <= 0.f && HasNextMap())
		{
			GetWorld()->GetAuthGameMode<AigruliaGameMode>()->TravelTo(NextMap);
		}
		return;
	}

	int32 Players = 0;
	int32 Inside = 0;
	int32 AtPortal = 0;
	for (const APlayerState* PlayerState : GetWorld()->GetGameState()->PlayerArray)
	{
		const AigruliaCharacter* Player = PlayerState ? PlayerState->GetPawn<AigruliaCharacter>() : nullptr;
		if (Player && Player->IsAlive())
		{
			++Players;
			Inside += FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()) < HoldRadius;
			AtPortal += FVector::Dist2D(Player->GetActorLocation(), PortalLocation) < 250.f;
		}
	}
	// Несуть: на точці не людина, а лампада
	const bool bCarry = Goal == EigruliaGoal::Carry && Lantern;
	bHeld = bCarry ? Lantern->GetCarrier() != nullptr : Inside > 0;

	if (State == EigruliaYardState::Portal)
	{
		if (Players > 0 && AtPortal == Players)
		{
			State = EigruliaYardState::Cleared;
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] YARD CLEARED"));
			// Команда пішла: решта ворогів не добиває її на порозі
			for (TActorIterator<AigruliaEnemy> It(GetWorld()); It; ++It)
			{
				It->Destroy();
			}
			if (AigruliaGameState* Run = GetWorld()->GetGameState<AigruliaGameState>())
			{
				Run->bRunWon = !HasNextMap();
			}
		}
		return;
	}
	if (Goal == EigruliaGoal::Boss)
	{
		if (Players > 0 && TickBoss())
		{
			OpenPortal();
		}
		return;
	}
	if (State == EigruliaYardState::Waiting)
	{
		if (!bHeld)
		{
			return;
		}
		State = EigruliaYardState::Holding;
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] yard hold STARTED"));
		if (Goal == EigruliaGoal::KillElite)
		{
			SendElite(GetActorLocation());
		}
	}

	// Шкала росте, поки на точці є хоч хтось. Вийшли всі, вона просто чекає
	if (Goal == EigruliaGoal::KillElite)
	{
		const AigruliaEnemy* Elite = EliteActor.Get();
		const UAbilitySystemComponent* ASC = Elite ? Elite->GetAbilitySystemComponent() : nullptr;
		Progress = Elite && !Elite->IsDead() && ASC ? FMath::Min(1.f - ASC->GetNumericAttribute(UigruliaAttributeSet::GetHealthAttribute())
			/ FMath::Max(ASC->GetNumericAttribute(UigruliaAttributeSet::GetMaxHealthAttribute()), 1.f), 0.99f) : 1.f;
	}
	else if (bCarry)
	{
		const float Left = FVector::Dist2D(Lantern->GetActorLocation(), GetActorLocation());
		const float Whole = FMath::Max(FVector::Dist2D(ItemLocation, GetActorLocation()), 1.f);
		Progress = Left < HoldRadius ? 1.f : FMath::Clamp(1.f - Left / Whole, 0.f, 0.99f);
		if (Progress >= 1.f)
		{
			Lantern->Deliver(GetActorLocation());
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] lantern DELIVERED"));
		}
	}
	else if (bHeld)
	{
		Progress = FMath::Min(Progress + DeltaSeconds / FMath::Max(HoldTime, 1.f), 1.f);
	}
	if (Progress >= 1.f)
	{
		OpenPortal();
		return;
	}

	if (!bEliteSent && Elites.Num() > 0 && Progress >= EliteProgress)
	{
		SendElite(ChooseSpawnPoint());
	}

	WaveTimer -= DeltaSeconds;
	CheckTimer -= DeltaSeconds;
	if (CheckTimer <= 0.f && Players > 0)
	{
		CheckTimer = 0.5f;
		if (WaveTimer <= 0.f || (WaveTimer < WaveInterval - 5.f && CountAlive() <= 1))
		{
			StartWave(Players);
		}
	}
}

bool AigruliaWaveDirector::TickBoss()
{
	AigruliaGameMode* GameMode = GetWorld()->GetAuthGameMode<AigruliaGameMode>();
	if (!bBossPlaced)
	{
		// Стоять на місцях з самого початку, обличчям до входу
		bBossPlaced = true;
		const FRotator Facing = (GuardLocation - GetActorLocation()).Rotation();
		if (GuardData)
		{
			Guard = GameMode->SpawnEnemy(GuardLocation + FVector(0.f, 0.f, 100.f), Facing, GuardData);
		}
		if (BossData)
		{
			EliteActor = GameMode->SpawnEnemy(GetActorLocation() + FVector(0.f, 0.f, 100.f), Facing, BossData);
		}
	}
	if (!bGateOpen && (!Guard.IsValid() || Guard->IsDead()))
	{
		bGateOpen = true;
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] GATE opens"));
		for (TActorIterator<AigruliaGate> It(GetWorld()); It; ++It)
		{
			It->Open();
		}
		// Перепочинок перед босом
		for (TActorIterator<AigruliaCharacter> It(GetWorld()); It; ++It)
		{
			AigruliaPlayerState* Player = It->IsAlive() ? It->GetPlayerState<AigruliaPlayerState>() : nullptr;
			if (Player)
			{
				Player->RestoreFullHealth();
			}
		}
	}
	const AigruliaEnemy* Boss = EliteActor.Get();
	if (!Boss || Boss->IsDead())
	{
		Progress = 1.f;
		return true;
	}
	if (State == EigruliaYardState::Waiting && Boss->IsAlerted())
	{
		State = EigruliaYardState::Holding;
	}
	return false;
}

FVector AigruliaWaveDirector::ChooseSpawnPoint() const
{
	if (SpawnPoints.IsEmpty())
	{
		return GetActorLocation();
	}
	TArray<FVector> Far;
	TMap<FVector, float> Distance;
	for (const FVector& Point : SpawnPoints)
	{
		float Nearest = TNumericLimits<float>::Max();
		for (const APlayerState* PlayerState : GetWorld()->GetGameState()->PlayerArray)
		{
			if (const APawn* Player = PlayerState ? PlayerState->GetPawn() : nullptr)
			{
				Nearest = FMath::Min(Nearest, static_cast<float>(FVector::Dist(Player->GetActorLocation(), Point)));
			}
		}
		if (Nearest > 1200.f)
		{
			Far.Add(Point);
			Distance.Add(Point, Nearest);
		}
	}
	if (Goal == EigruliaGoal::Carry && Far.Num() > 3)
	{
		// Команда йде довгою картою: вороги виходять поруч з нею, а не з протилежного кінця
		Far.Sort([&Distance](const FVector& A, const FVector& B) { return Distance[A] < Distance[B]; });
		Far.SetNum(3);
	}
	const TArray<FVector>& From = Far.IsEmpty() ? SpawnPoints : Far;
	return From[FMath::RandHelper(From.Num())];
}

void AigruliaWaveDirector::StartWave(int32 Players)
{
	++Wave;
	WaveTimer = WaveInterval;

	float Credits = (BaseCredits + CreditsPerWave * (Wave - 1)) * (1.f + CreditsPerPlayer * (Players - 1));
	int32 Room = MaxAlive - CountAlive();
	TMap<const UigruliaEnemyData*, int32> Bought;
	int32 Total = 0;

	// Хвиля заходить з двох боків
	const FVector Gates[] = { ChooseSpawnPoint(), ChooseSpawnPoint() };
	while (Room > 0)
	{
		TArray<const FigruliaWaveUnit*> Options;
		for (const FigruliaWaveUnit& Unit : Units)
		{
			if (Unit.Data && Unit.FirstWave <= Wave && Unit.Cost > 0 && Unit.Cost <= Credits
				&& CountAlive(Unit.Data) < Unit.MaxAlive)
			{
				Options.Add(&Unit);
			}
		}
		if (Options.IsEmpty())
		{
			break;
		}
		const FigruliaWaveUnit* Pick = Options[FMath::RandHelper(Options.Num())];
		Credits -= Pick->Cost;
		--Room;
		SpawnUnit(Pick->Data, Gates[Total++ % 2]);
	}
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] yard WAVE %d: %d enemies, alive %d"), Wave, Total, CountAlive());
}

void AigruliaWaveDirector::SendElite(const FVector& Near)
{
	bEliteSent = true;
	if (UigruliaEnemyData* Data = GetGameInstance()->GetSubsystem<UigruliaRunSubsystem>()->ChooseElite(Elites))
	{
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] yard ELITE enters: %s"), *Data->GetName());
		EliteActor = SpawnUnit(Data, Near);
	}
}

AigruliaEnemy* AigruliaWaveDirector::SpawnUnit(UigruliaEnemyData* Data, const FVector& Near)
{
	AigruliaGameMode* GameMode = GetWorld()->GetAuthGameMode<AigruliaGameMode>();
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!GameMode)
	{
		return nullptr;
	}
	FVector Spot = Near + FVector(FMath::FRandRange(-220.f, 220.f), FMath::FRandRange(-220.f, 220.f), 0.f);
	FNavLocation OnNav;
	if (Nav && Nav->ProjectPointToNavigation(Spot, OnNav, FVector(250.f, 250.f, 300.f)))
	{
		Spot = OnNav.Location;
	}
	AigruliaEnemy* Enemy = GameMode->SpawnEnemy(Spot + FVector(0.f, 0.f, 100.f), (GetActorLocation() - Spot).Rotation(), Data);
	if (Enemy)
	{
		Enemy->SetAlerted(); // хвиля одразу йде в бій
	}
	return Enemy;
}

void AigruliaWaveDirector::OpenPortal()
{
	State = EigruliaYardState::Portal;
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] yard HELD, portal opens"));
	FigruliaFxData Column;
	Column.Shape = EigruliaFxShape::Column;
	Column.Size = 150.f;
	Column.Color = FLinearColor(0.5f, 0.1f, 1.5f);
	Column.Life = 100000.f;
	Column.bSteady = true;
	AigruliaFx::Spawn(GetWorld(), PortalLocation + FVector(0.f, 0.f, 200.f), Column);
}
