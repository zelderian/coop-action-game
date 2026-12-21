// Координатор загону: хто з ворогів тисне, хто обходить, хто чекає.
// Працює тільки на сервері, рішення приймає 5 разів на секунду

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "igruliaSquadSubsystem.generated.h"

class AigruliaEnemy;
class AigruliaCharacter;

/** Загін = усі вороги, які зараз б'ються з одним гравцем */
struct FigruliaSquad
{
	/** Кут кільця навколо гравця (градуси) */
	float BaseAngle = 0.f;
	float SpinDirection = 1.f;
	float SpinTimer = 0.f;

	/** Час до наступного дозволу на удар */
	float GrantTimer = 0.8f;

	// Натиск: сигнал, спільна атака, пауза для гравця
	float OnslaughtTimer = 6.f;
	float SignalTimer = 0.f;
	float RestTimer = 0.f;
	bool bSignal = false;
	bool bOnslaught = false;
	bool bInitialized = false;

	// Висота: на чому стоїть гравець і скільки ворогів там поміститься без тисняви
	float GroundZ = 0.f;
	bool bElevated = false;
	int32 Capacity = 99;
	TArray<TWeakObjectPtr<AigruliaEnemy>> Climbers;

	// Лучники
	float ShotTimer = 2.f;
	bool bVolley = false;

	/** Поруч б'ється еліта: рядові розступаються колом і чекають */
	bool bDuel = false;

	/** Праведник, який зараз веде ритуал: щит закриває його */
	TWeakObjectPtr<AigruliaEnemy> RitualPriest;
};

/** Вогнева позиція лучника */
struct FigruliaPerch
{
	FVector Location = FVector::ZeroVector;
	float Timer = 0.f;
	bool bValid = false;

	/** Скільки лучник мовчить, скільки йде до позиції і скільки не бачить ціль (с) */
	float Silent = 0.f;
	float Travel = 0.f;
	float Blind = 0.f;
};

UCLASS()
class UigruliaSquadSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	void RegisterEnemy(AigruliaEnemy* Enemy);
	void UnregisterEnemy(AigruliaEnemy* Enemy);

	/** Підняти тривогу: ворог і всі союзники поруч починають бій */
	void Alert(AigruliaEnemy* Enemy);

	/** Чи є поруч живий праведник, здатний підняти цього ворога */
	bool HasPriestNear(const AigruliaEnemy* Fallen) const;

	/** Чи йде зараз ритуал над цим ядром */
	bool IsBeingRevived(const AigruliaEnemy* Fallen) const;

	/** Живий гравець, який найдалі від напарників. Один у грі = він сам */
	AigruliaCharacter* FindLoneliestPlayer() const;

private:
	/** Відстань до найближчого живого напарника */
	float AllyDistance(const AigruliaCharacter* Player) const;

	TArray<TWeakObjectPtr<AigruliaEnemy>> Enemies;
	TMap<TWeakObjectPtr<AigruliaCharacter>, FigruliaSquad> Squads;
	TMap<TWeakObjectPtr<AigruliaEnemy>, FigruliaPerch> Perches;

	/** Де вартують ті, хто не лізе нагору */
	TMap<TWeakObjectPtr<AigruliaEnemy>, FigruliaPerch> Guards;
	float ThinkTimer = 0.f;

	void Think(float DeltaTime);
	AigruliaCharacter* ChooseTarget(const AigruliaEnemy* Enemy, const TArray<AigruliaCharacter*>& Players,
		const TMap<AigruliaCharacter*, int32>& Load) const;
	void UpdateSquad(AigruliaCharacter* Player, FigruliaSquad& Squad, TArray<AigruliaEnemy*>& Members, float DeltaTime);
	/** Чи стоїть гравець на вузькому підвищенні і хто з ворогів лізе до нього, а хто тримає підступи */
	void UpdateTerrain(AigruliaCharacter* Player, FigruliaSquad& Squad, TArray<AigruliaEnemy*>& Members);
	void UpdateElites(AigruliaCharacter* Player, FigruliaSquad& Squad, TArray<AigruliaEnemy*>& Elites);
	void UpdateArchers(AigruliaCharacter* Player, FigruliaSquad& Squad, TArray<AigruliaEnemy*>& Archers, float DeltaTime);
	void UpdatePriests(AigruliaCharacter* Player, FigruliaSquad& Squad, TArray<AigruliaEnemy*>& Priests, const TArray<AigruliaEnemy*>& Melee, float DeltaTime);
	AigruliaEnemy* FindCoreFor(const AigruliaEnemy* Priest) const;
	float NearestPlayerDistance(const FVector& Point) const;
	bool FindBackSpot(const AigruliaEnemy* Priest, const AigruliaCharacter* Player, const TArray<AigruliaEnemy*>& Melee, FVector& OutLocation) const;
	bool FindPerch(const AigruliaEnemy* Archer, const AigruliaCharacter* Player, FVector& OutLocation) const;
	void UpdateAttacks(AigruliaCharacter* Player, FigruliaSquad& Squad, TArray<AigruliaEnemy*>& Members, int32 SquadSize, float DeltaTime);
	void UpdatePositions(AigruliaCharacter* Player, FigruliaSquad& Squad, TArray<AigruliaEnemy*>& Members, float DeltaTime);

	/** Одинак біжить по підмогу, якщо поруч є загін, який ще не помітив гравців */
	bool TryCallForHelp(AigruliaEnemy* Enemy);
};
