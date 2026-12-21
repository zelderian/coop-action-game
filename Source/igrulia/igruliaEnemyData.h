// Дані ворога: новий тип ворога = новий Data Asset, а не новий код.
// Значення за замовчуванням описують мечника з «Пустих лат»

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "igruliaStatus.h"
#include "igruliaTags.h"
#include "igruliaEnemyData.generated.h"

class AigruliaEnemy;
class UAnimSequence;
class USoundBase;
class USkeletalMesh;
class UStaticMesh;
class UMaterialInterface;

/** Як ворог тримає зброю і б'є нею */
UENUM(BlueprintType)
enum class EigruliaWeaponStyle : uint8
{
	Sword,
	Halberd,
	Bow,
	Staff,
	Daggers
};

/** Анімація дії. Час замаху й удару береться з даних атаки, анімація сама підганяється під нього */
USTRUCT(BlueprintType)
struct FigruliaActionClip
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clip")
	TObjectPtr<UAnimSequence> Sequence;

	/** Секунда анімації, де замах закінчено */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clip")
	float Ready = 0.28f;

	/** Секунда анімації, де зброя влучає */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clip")
	float Hit = 0.45f;

	/** Секунда анімації, де рух удару завершено */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clip")
	float End = 0.9f;
};

USTRUCT(BlueprintType)
struct FigruliaMoveAnims
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	TObjectPtr<UAnimSequence> Idle;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	TObjectPtr<UAnimSequence> WalkForward;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	TObjectPtr<UAnimSequence> WalkBack;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	TObjectPtr<UAnimSequence> WalkLeft;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	TObjectPtr<UAnimSequence> WalkRight;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	TObjectPtr<UAnimSequence> JogForward;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	TObjectPtr<UAnimSequence> JogBack;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	TObjectPtr<UAnimSequence> JogLeft;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	TObjectPtr<UAnimSequence> JogRight;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	TObjectPtr<UAnimSequence> Fall;
};

/** Додаткова атака: ворог вибирає її випадково серед тих, що підходять за відстанню */
USTRUCT(BlueprintType)
struct FigruliaEnemyAttack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	float Damage = 15.f;

	/** На яку відстань дістає (см) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	float Reach = 180.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	float Radius = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	float WindupTime = 0.7f;

	/** Скільки ворог відкритий після удару (с) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	float RecoveryTime = 0.f;

	/** Відкидання гравця (см/с) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	float Knockback = 0.f;

	/** Б'є щитом: щит при цьому не опускається */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	bool bWithShield = false;

	/** Хвиля темряви: летить прямо на Reach. Нижче EnragedHealth за нею йде друга, широка */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	bool bWave = false;

	/** Удар об землю: коло радіуса Reach навколо ворога. Можна вийти з кола або перестрибнути. Вибиває лампаду з рук */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	bool bSlam = false;

	/** Випад: скільки пролітає вперед перед ударом (см) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	float Lunge = 0.f;

	/** На яких фазах боса доступна: 1 = лицар, 2 = збирач, 4 = темрява (можна скласти). 0 = завжди */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	int32 Stages = 0;

	/** Своя пауза між такими атаками (с) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	float Cooldown = 0.f;

	/** Ближче цієї відстані не використовує (см) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	float MinDistance = 0.f;

	/** Анімація цієї атаки. Порожня = як в основної */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack")
	FigruliaActionClip Clip;
};

UCLASS(BlueprintType)
class UigruliaEnemyData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UigruliaEnemyData();

	// ----- Стати -----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1"))
	float MaxHealth = 60.f;

	/** Біг: наздоганяє гравця або йде в атаку */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
	float RunSpeed = 420.f;

	/** Крок: обходить гравця, тримаючи дистанцію */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
	float CircleSpeed = 230.f;

	/** З якої відстані помічає гравця (см) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
	float SightRange = 2500.f;

	// ----- Атака -----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	float AttackDamage = 15.f;

	/** На якій відстані починає атаку (см) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	float AttackRange = 180.f;

	/** Радіус сфери удару (см) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	float AttackRadius = 90.f;

	/** Тривалість телеграфу (с) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	float WindupTime = 0.7f;

	/** Пауза між атаками (с) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	float AttackCooldown = 1.5f;

	/** Шанс подвійного удару */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0", ClampMax = "1"))
	float DoubleStrikeChance = 0.3f;

	/** Телеграф другого удару (с) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	float SecondWindupTime = 0.4f;

	/** Скільки ворог відкритий після подвійного удару (с) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	float DoubleStrikeRecovery = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	TArray<FigruliaEnemyAttack> ExtraAttacks;

	/** Ударів у серії. 1 = звичайна атака. Пауза між ударами = SecondWindupTime */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "1"))
	int32 ComboHits = 1;

	/** Частка шкоди всіх ударів серії, крім останнього */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0", ClampMax = "1"))
	float ComboDamageScale = 0.4f;

	// ----- Тіньовий асасин -----

	/** Зникає і з'являється за спиною найсамотнішого гравця. Після серії відскакує */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shadow")
	bool bShadow = false;

	/** Скільки його не видно (с) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shadow", meta = (EditCondition = "bShadow"))
	float VanishTime = 1.6f;

	/** Попередження: очі й звук перед атакою (с). Удар у цей час оглушує його на StunTime */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shadow", meta = (EditCondition = "bShadow"))
	float EmergeTime = 0.8f;

	/** На якій відстані за спиною виходить (см) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shadow", meta = (EditCondition = "bShadow"))
	float EmergeDistance = 190.f;

	/** На скільки довше чекає, якщо поруч із ціллю напарник (с) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shadow", meta = (EditCondition = "bShadow"))
	float TogetherDelay = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shadow", meta = (EditCondition = "bShadow"))
	TObjectPtr<USoundBase> EmergeSound;

	/** Положення ока від голови: вперед, убік, вгору */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shadow", meta = (EditCondition = "bShadow"))
	FVector EyeOffset = FVector(15.f, 4.f, 9.f);

	// ----- Еліта -----

	/** Б'ється сам: рядові розступаються. Після перемоги кожен гравець вибирає відлуння */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elite")
	bool bElite = false;

	/** З яких афіксів сервер вибирає випадковий */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elite", meta = (EditCondition = "bElite"))
	TArray<EigruliaAffix> Affixes;

	/** Частка HP, нижче якої сигнатурний прийом подвоюється */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elite", meta = (EditCondition = "bElite"))
	float EnragedHealth = 0.5f;

	/** Досвід кожному гравцеві за перемогу */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 XpReward = 10;

	/** Що команда поглинає з нього після першої перемоги */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elite")
	EigruliaAbsorb Absorb = EigruliaAbsorb::None;

	/** Ім'я на великій смузі HP вгорі екрана (страж, бос). Порожнє = звичайна смужка над головою */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elite")
	FString Title;

	/** Далі цієї відстані від свого місця не відходить, і звідти його не поранити (см). 0 = без прив'язки */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elite")
	float LeashRadius = 0.f;

	/** Власний клас для ворога з особливими правилами (бос). Порожній = звичайний */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elite")
	TSubclassOf<AigruliaEnemy> ActorClass;

	// ----- Типи шкоди -----

	/** Множники отриманої шкоди: 1.5 = слабкий, 0.5 = стійкий. Чого немає в списку, те 1.0 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resistance")
	TMap<FGameplayTag, float> DamageMultipliers;

	float GetDamageMultiplier(const FGameplayTagContainer& Types) const
	{
		float Result = 1.f;
		for (const TPair<FGameplayTag, float>& Pair : DamageMultipliers)
		{
			if (Types.HasTag(Pair.Key))
			{
				Result *= Pair.Value;
			}
		}
		return Result;
	}

	// ----- Щит -----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shield")
	bool bHasShield = false;

	/** Частка шкоди, яку щит зупиняє спереду */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shield", meta = (EditCondition = "bHasShield", ClampMin = "0", ClampMax = "1"))
	float ShieldBlock = 1.f;

	/** Половина кута, який закриває щит (градуси) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shield", meta = (EditCondition = "bHasShield"))
	float ShieldHalfAngle = 65.f;

	/** Швидкість повороту (градуси/с). Повільного можна обійти */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
	float TurnSpeed = 450.f;

	// ----- Лучник -----

	/** Стріляє замість ближнього бою і шукає вигідну висоту */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged")
	bool bRanged = false;

	/** Після скількох пострілів міняє позицію */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ranged", meta = (EditCondition = "bRanged"))
	int32 ShotsPerPosition = 3;

	// ----- Темний праведник -----

	/** Тримається позаду, кидає темні снаряди і піднімає полеглих */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Priest")
	bool bPriest = false;

	/** Скільки триває ритуал (с). Будь-яка шкода перериває */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Priest", meta = (EditCondition = "bPriest"))
	float RitualTime = 3.f;

	/** З якої відстані праведник дістає до ядра (см) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Priest", meta = (EditCondition = "bPriest"))
	float RitualRange = 600.f;

	/** Пауза між ритуалами (с) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Priest", meta = (EditCondition = "bPriest"))
	float RitualCooldown = 4.f;

	/** Оглушення після перерваного ритуалу (с) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Priest", meta = (EditCondition = "bPriest"))
	float StunTime = 2.f;

	/** Скільки останнє ядро лежить і чекає праведника (с) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core")
	float FinalCoreTime = 8.f;

	// ----- Модель і анімації. Нова модель = інший файл у цих полях, код не змінюється -----

	/** Порожня = старий циліндр */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	float MeshScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	EigruliaWeaponStyle WeaponStyle = EigruliaWeaponStyle::Sword;

	/** Модель зброї. Порожня = заглушка з простих фігур */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TObjectPtr<UStaticMesh> WeaponMesh;

	/** Положення моделі зброї в руці: Z уздовж леза */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	FTransform WeaponOffset;

	/** Шолом або капюшон */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TObjectPtr<UStaticMesh> HeadMesh;

	/** Положення шолома: X вперед, Z вгору від голови */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	FTransform HeadOffset;

	/** Світіння поверх моделі для телеграфу */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Model")
	TObjectPtr<UMaterialInterface> GlowMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	FigruliaMoveAnims MoveAnims;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	FigruliaActionClip AttackClip;

	/** Другий удар серії */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	FigruliaActionClip SecondAttackClip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	FigruliaActionClip SignalClip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	FigruliaActionClip RitualClip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	FigruliaActionClip StunClip;

	/** Звідси беруться пальці, стиснуті на зброї */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimSequence> GripPose;

	/** Код сам ставить руки в пози замаху й удару. Вимкнути, коли будуть готові анімації атак */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	bool bProceduralArms = true;

	FigruliaActionClip GetAttackClip(int32 Index) const
	{
		return ExtraAttacks.IsValidIndex(Index - 1) && ExtraAttacks[Index - 1].Clip.Sequence ? ExtraAttacks[Index - 1].Clip : AttackClip;
	}

	// ----- Колір і розміри заглушки -----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	FLinearColor BodyColor = FLinearColor(0.05f, 0.05f, 0.07f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	float BodyWidth = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	float WeaponLength = 1.2f;

	// ----- Ядро (правило виміру «Пусті лати») -----

	/** Розбитий обладунок лишає ядро: не добили, і ворог збирається знову */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core")
	bool bHasCore = true;

	/** Скільки є часу, щоб добити ядро (с) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core", meta = (EditCondition = "bHasCore"))
	float ReassembleTime = 4.f;

	/** Скільки разів збирається сам. Потім гине остаточно */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core", meta = (EditCondition = "bHasCore"))
	int32 MaxReassembles = 1;

	/** Частка HP після збирання */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core", meta = (EditCondition = "bHasCore", ClampMin = "0.05", ClampMax = "1"))
	float ReassembleHealthFraction = 0.5f;
};
