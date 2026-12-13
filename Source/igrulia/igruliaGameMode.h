// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "igruliaGameMode.generated.h"

/**
 *  GameMode забігу (існує тільки на сервері)
 */
UCLASS(abstract)
class AigruliaGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	/** Constructor */
	AigruliaGameMode();

	/** Перевірити, чи лишився хтось живий. Викликають персонажі при зміні стану */
	void CheckTeamWipe();

	/**
	 * Повернути гравця з остаточної смерті: нове тіло на PlayerStart з повним HP.
	 * Сюди підключиться вибраний спосіб відродження (портал / ритуал), поки що викликає тільки ReviveAll
	 */
	void RevivePlayer(AController* Controller);

	/** Налагодження: підняти всіх у нокауті й повернути всіх мертвих */
	void DebugReviveAll();
};
