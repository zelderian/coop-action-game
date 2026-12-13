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

	/** Налагодження: заспавнити ворогів перед гравцем */
	void DebugSpawnEnemies(APawn* NearPawn, int32 Count);

	/** Множник шкоди між гравцями однієї команди (0 = шкоди немає) */
	float GetFriendlyFireScale() const { return bFriendlyFire ? FriendlyFireDamageScale : 0.f; }

protected:

	/** Кого спавнить команда SpawnEnemy */
	UPROPERTY(EditDefaultsOnly, Category="Enemies")
	TSubclassOf<class AigruliaEnemy> DebugEnemyClass;

	/** Шкода по своїх (гравцях і, пізніше, призваних). Змінюється в BP_ThirdPersonGameMode */
	UPROPERTY(EditDefaultsOnly, Category="Rules")
	bool bFriendlyFire = true;

	/** Яка частка шкоди проходить по своїх */
	UPROPERTY(EditDefaultsOnly, Category="Rules", meta=(EditCondition="bFriendlyFire", ClampMin="0.0", ClampMax="1.0"))
	float FriendlyFireDamageScale = 0.5f;
};
