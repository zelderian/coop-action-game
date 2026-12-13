// Copyright Epic Games, Inc. All Rights Reserved.

#include "igruliaGameMode.h"
#include "igrulia.h"
#include "igruliaHUD.h"
#include "igruliaPlayerState.h"
#include "igruliaGameState.h"
#include "igruliaCharacter.h"
#include "igruliaTags.h"
#include "AbilitySystemComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"

AigruliaGameMode::AigruliaGameMode()
{
	HUDClass = AigruliaHUD::StaticClass();
	PlayerStateClass = AigruliaPlayerState::StaticClass();
	GameStateClass = AigruliaGameState::StaticClass();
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
