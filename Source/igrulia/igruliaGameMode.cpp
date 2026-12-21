// Copyright Epic Games, Inc. All Rights Reserved.

#include "igruliaGameMode.h"
#include "igrulia.h"
#include "igruliaHUD.h"
#include "igruliaPlayerState.h"
#include "igruliaGameState.h"
#include "igruliaCharacter.h"
#include "igruliaEnemy.h"
#include "igruliaEnemyData.h"
#include "igruliaDamage.h"
#include "igruliaBalance.h"
#include "igruliaRun.h"
#include "igruliaTags.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "AbilitySystemComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"

AigruliaGameMode::AigruliaGameMode()
{
	HUDClass = AigruliaHUD::StaticClass();
	PlayerStateClass = AigruliaPlayerState::StaticClass();
	GameStateClass = AigruliaGameState::StaticClass();
	DebugEnemyClass = AigruliaEnemy::StaticClass();

	// Клієнти не відключаються під час зміни карти, PlayerState передає свій стан новому
	bUseSeamlessTravel = true;
}

void AigruliaGameMode::TravelTo(const FString& Map)
{
	if (bTravelling || Map.IsEmpty())
	{
		return;
	}
	bTravelling = true;
	bUseSeamlessTravel = true;
	GetGameInstance()->GetSubsystem<UigruliaRunSubsystem>()->ContinueRun();
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] TRAVEL to %s"), *Map);
	GetWorld()->ServerTravel(GetNetMode() == NM_Standalone ? Map : Map + TEXT("?listen"));
}

void AigruliaGameMode::StartNewRun()
{
	if (!bTravelling)
	{
		TravelTo(FirstMap);
		GetGameInstance()->GetSubsystem<UigruliaRunSubsystem>()->BeginNewRun();
	}
}

void AigruliaGameMode::CheckTeamWipe()
{
	AigruliaGameState* State = GetGameState<AigruliaGameState>();
	if (!State)
	{
		return;
	}

	bool bAnyoneAlive = false;
	for (APlayerState* PlayerState : State->PlayerArray)
	{
		const AigruliaCharacter* Character = PlayerState ? PlayerState->GetPawn<AigruliaCharacter>() : nullptr;
		if (Character && Character->IsAlive())
		{
			bAnyoneAlive = true;
			break;
		}
	}

	if (State->bRunLost != !bAnyoneAlive)
	{
		State->bRunLost = !bAnyoneAlive;
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] RUN %s"), State->bRunLost ? TEXT("LOST (team wipe)") : TEXT("CONTINUES"));
	}
}

void AigruliaGameMode::RevivePlayer(AController* Controller)
{
	if (!Controller || Controller->GetPawn())
	{
		return;
	}

	AigruliaPlayerState* PS = Controller->GetPlayerState<AigruliaPlayerState>();
	if (!PS)
	{
		return;
	}

	// Старе тіло прибираємо
	for (TActorIterator<AigruliaCharacter> It(GetWorld()); It; ++It)
	{
		if (It->GetLifeState() == EigruliaLifeState::Dead && It->GetDeadOwnerState() == PS)
		{
			It->Destroy();
		}
	}

	if (UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent())
	{
		ASC->RemoveLooseGameplayTag(igruliaTags::StateDead(), 1, EGameplayTagReplicationState::TagOnly);
	}
	PS->RestoreFullHealth();

	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s returns from death"), *PS->GetPlayerName());
	RestartPlayer(Controller);
	CheckTeamWipe();
}

void AigruliaGameMode::DebugReviveAll()
{
	for (FConstControllerIterator It = GetWorld()->GetControllerIterator(); It; ++It)
	{
		AController* Controller = It->Get();
		if (!Controller)
		{
			continue;
		}

		if (AigruliaCharacter* Character = Controller->GetPawn<AigruliaCharacter>())
		{
			Character->ReviveFromDowned();
		}
		else if (Controller->IsPlayerController())
		{
			RevivePlayer(Controller);
		}
	}
	CheckTeamWipe();
}

void AigruliaGameMode::DebugSpawnEnemies(APawn* NearPawn, int32 Count)
{
	if (NearPawn)
	{
		// За 8 м перед гравцем, обличчям до нього
		const FRotator Facing(0.f, NearPawn->GetActorRotation().Yaw, 0.f);
		SpawnEnemiesAt(NearPawn->GetActorLocation() + Facing.Vector() * 800.f, (-Facing.Vector()).Rotation(), Count);
	}
}

void AigruliaGameMode::SpawnEnemiesAt(const FVector& Center, const FRotator& Facing, int32 Count, UigruliaEnemyData* Data)
{
	if (!DebugEnemyClass)
	{
		return;
	}

	TArray<UigruliaEnemyData*> Squad;
	Squad.Init(Data ? Data : DebugEnemyData.Get(), FMath::Clamp(Count, 1, 20));
	SpawnSquadAt(Center, Facing, Squad);
}

AigruliaEnemy* AigruliaGameMode::SpawnEnemy(const FVector& Location, const FRotator& Facing, UigruliaEnemyData* Data)
{
	const FTransform Transform(FRotator(0.f, Facing.Yaw, 0.f), Location);
	AigruliaEnemy* Enemy = GetWorld()->SpawnActorDeferred<AigruliaEnemy>(Data && Data->ActorClass ? Data->ActorClass.Get() : DebugEnemyClass.Get(), Transform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (Enemy)
	{
		if (Data)
		{
			Enemy->SetData(Data);
		}
		Enemy->FinishSpawning(Transform);
	}
	return Enemy;
}

void AigruliaGameMode::SpawnSquadAt(const FVector& Center, const FRotator& Facing, const TArray<UigruliaEnemyData*>& Squad)
{
	const FVector Right = FRotationMatrix(Facing).GetUnitAxis(EAxis::Y);
	for (int32 i = 0; i < Squad.Num(); ++i)
	{
		const AigruliaEnemy* Enemy = SpawnEnemy(Center + Right * ((i - (Squad.Num() - 1) * 0.5f) * 200.f) + FVector(0.f, 0.f, 50.f), Facing, Squad[i]);
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] spawned %s (%s)"), *GetNameSafe(Enemy), *GetNameSafe(Squad[i]));
	}
}

void AigruliaGameMode::DebugHitEnemies(float Damage, const FString& Type)
{
	const FGameplayTag Tag = Type == TEXT("Fire") ? igruliaTags::ElementFire()
		: Type == TEXT("Frost") ? igruliaTags::ElementFrost()
		: Type == TEXT("Lightning") ? igruliaTags::ElementLightning() : igruliaTags::DamagePhysical();
	for (TActorIterator<AigruliaEnemy> It(GetWorld()); It; ++It)
	{
		UAbilitySystemComponent* ASC = It->GetAbilitySystemComponent();
		if (It->IsDead() || !ASC)
		{
			continue;
		}
		igruliaDamage::Apply(ASC, ASC, Damage, Tag);
	}
}

void AigruliaGameMode::DebugClearEnemies()
{
	for (TActorIterator<AigruliaEnemy> It(GetWorld()); It; ++It)
	{
		It->Destroy();
	}
}

void AigruliaGameMode::HandleEnemyKilled(AigruliaEnemy* Enemy, AigruliaPlayerState* Killer)
{
	const int32 Reward = Enemy->GetData()->XpReward;
	for (APlayerState* State : GameState->PlayerArray)
	{
		AigruliaPlayerState* Player = Cast<AigruliaPlayerState>(State);
		if (!Player)
		{
			continue;
		}
		Player->AddXp(Player == Killer ? FMath::RoundToInt(Reward * (1.f + UigruliaBalance::Get().XpFinisherBonus)) : Reward);
		if (Enemy->IsElite())
		{
			Player->QueueEchoOffer(Enemy->GetAffix());
			Player->Absorb(Enemy->GetData()->Absorb);
		}
	}
	if (Killer)
	{
		Killer->HandleKill();
	}
}
