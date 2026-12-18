#include "igruliaWaveDirector.h"
#include "igrulia.h"
#include "igruliaCharacter.h"
#include "igruliaEnemy.h"
#include "igruliaEnemyData.h"
#include "igruliaFx.h"
#include "igruliaGameMode.h"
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
	DOREPLIFETIME(AigruliaWaveDirector, PortalLocation);
	DOREPLIFETIME(AigruliaWaveDirector, State);
	DOREPLIFETIME(AigruliaWaveDirector, Progress);
	DOREPLIFETIME(AigruliaWaveDirector, Wave);
	DOREPLIFETIME(AigruliaWaveDirector, bHeld);
}

void AigruliaWaveDirector::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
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
	if (!HasAuthority() || State == EigruliaYardState::Cleared || !GetWorld()->GetGameState())
	{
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
	bHeld = Inside > 0;

	if (State == EigruliaYardState::Portal)
	{
		if (Players > 0 && AtPortal == Players)
		{
			State = EigruliaYardState::Cleared;
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] YARD CLEARED"));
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
	}

	// Шкала росте, поки на точці є хоч хтось. Вийшли всі, вона просто чекає
	if (bHeld)
	{
		Progress = FMath::Min(Progress + DeltaSeconds / FMath::Max(HoldTime, 1.f), 1.f);
	}
	if (Progress >= 1.f)
	{
		OpenPortal();
		return;
	}

	if (!bEliteSent && Elite && Progress >= EliteProgress)
	{
		bEliteSent = true;
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] yard ELITE enters"));
		SpawnUnit(Elite, ChooseSpawnPoint());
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

FVector AigruliaWaveDirector::ChooseSpawnPoint() const
{
	if (SpawnPoints.IsEmpty())
	{
		return GetActorLocation();
	}
	TArray<FVector> Far;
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
		}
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

void AigruliaWaveDirector::SpawnUnit(UigruliaEnemyData* Data, const FVector& Near)
{
	AigruliaGameMode* GameMode = GetWorld()->GetAuthGameMode<AigruliaGameMode>();
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!GameMode)
	{
		return;
	}
	FVector Spot = Near + FVector(FMath::FRandRange(-220.f, 220.f), FMath::FRandRange(-220.f, 220.f), 0.f);
	FNavLocation OnNav;
	if (Nav && Nav->ProjectPointToNavigation(Spot, OnNav, FVector(250.f, 250.f, 300.f)))
	{
		Spot = OnNav.Location;
	}
	if (AigruliaEnemy* Enemy = GameMode->SpawnEnemy(Spot + FVector(0.f, 0.f, 100.f), (GetActorLocation() - Spot).Rotation(), Data))
	{
		Enemy->SetAlerted(); // хвиля одразу йде в бій
	}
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
