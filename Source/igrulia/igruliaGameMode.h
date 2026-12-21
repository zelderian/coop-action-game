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

	/** Налагодження: заспавнити Count ворогів дугою навколо точки. Data = nullptr означає DebugEnemyData */
	void SpawnEnemiesAt(const FVector& Center, const FRotator& Facing, int32 Count, class UigruliaEnemyData* Data = nullptr);

	/** Налагодження: завдати шкоди всім ворогам */
	void DebugHitEnemies(float Damage, const FString& Type);

	/** Заспавнити одного ворога */
	class AigruliaEnemy* SpawnEnemy(const FVector& Location, const FRotator& Facing, class UigruliaEnemyData* Data);

	/** Налагодження: загін з різних ворогів, по одному на кожен запис */
	void SpawnSquadAt(const FVector& Center, const FRotator& Facing, const TArray<class UigruliaEnemyData*>& Squad);

	/** Налагодження: прибрати всіх ворогів */
	void DebugClearEnemies();

	/** Ворог загинув: досвід усім, надбавка тому, хто добив, відлуння за еліту */
	void HandleEnemyKilled(class AigruliaEnemy* Enemy, class AigruliaPlayerState* Killer);

	/** Уся команда переходить на карту. HP, рівень, відлуння і герой переносяться, мертві повертаються */
	void TravelTo(const FString& Map);

	/** Почати забіг спочатку з першої карти */
	void StartNewRun();

	/** Множник шкоди між гравцями однієї команди (0 = шкоди немає) */
	float GetFriendlyFireScale() const { return bFriendlyFire ? FriendlyFireDamageScale : 0.f; }

protected:

	/** З якої карти починається забіг */
	UPROPERTY(EditDefaultsOnly, Category="Run")
	FString FirstMap = TEXT("/Game/Maps/Lvl_FortressYard");

	bool bTravelling = false;

	/** Кого спавнить команда SpawnEnemy */
	UPROPERTY(EditDefaultsOnly, Category="Enemies")
	TSubclassOf<class AigruliaEnemy> DebugEnemyClass;

	/** Дані для заспавнених командою (порожньо = мечник за замовчуванням) */
	UPROPERTY(EditDefaultsOnly, Category="Enemies")
	TObjectPtr<class UigruliaEnemyData> DebugEnemyData;

	/** Шкода по своїх (гравцях і, пізніше, призваних). Змінюється в BP_ThirdPersonGameMode */
	UPROPERTY(EditDefaultsOnly, Category="Rules")
	bool bFriendlyFire = true;

	/** Яка частка шкоди проходить по своїх */
	UPROPERTY(EditDefaultsOnly, Category="Rules", meta=(EditCondition="bFriendlyFire", ClampMin="0.0", ClampMax="1.0"))
	float FriendlyFireDamageScale = 0.5f;
};
