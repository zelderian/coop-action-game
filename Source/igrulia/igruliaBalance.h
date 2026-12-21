// Усі числа балансу в одному місці: Project Settings > Game > igrulia: баланс (зберігається в Config/DefaultGame.ini).
// Числа окремих ворогів живуть у їхніх Data Asset

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "igruliaBalance.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "igrulia: баланс"))
class UigruliaBalance : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	static const UigruliaBalance& Get() { return *GetDefault<UigruliaBalance>(); }

	// ----- Стани (афікси еліт, відлуння, заклинання) -----

	UPROPERTY(EditAnywhere, Config, Category = "Status")
	float BurnDuration = 3.5f;
	/** Шкода вогню за пів секунди */
	UPROPERTY(EditAnywhere, Config, Category = "Status")
	float BurnDamage = 2.f;
	UPROPERTY(EditAnywhere, Config, Category = "Status")
	float SlowDuration = 3.f;
	UPROPERTY(EditAnywhere, Config, Category = "Status", meta = (ClampMin = "0.1", ClampMax = "1"))
	float SlowSpeed = 0.6f;
	UPROPERTY(EditAnywhere, Config, Category = "Status")
	float BleedDuration = 6.f;
	/** Шкода кровотечі за пів секунди */
	UPROPERTY(EditAnywhere, Config, Category = "Status")
	float BleedDamage = 1.2f;
	UPROPERTY(EditAnywhere, Config, Category = "Status")
	float FreezeDuration = 1.5f;
	UPROPERTY(EditAnywhere, Config, Category = "Status")
	float ShockDuration = 3.f;
	/** На скільки більше шкоди отримує ціль під шоком */
	UPROPERTY(EditAnywhere, Config, Category = "Status")
	float ShockVulnerability = 0.2f;
	UPROPERTY(EditAnywhere, Config, Category = "Status")
	float ShockStagger = 0.4f;

	// ----- Досвід -----

	/** Досвід до другого рівня. Кожен наступний дорожчий на XpPerLevelGrowth */
	UPROPERTY(EditAnywhere, Config, Category = "Experience")
	int32 XpFirstLevel = 100;
	UPROPERTY(EditAnywhere, Config, Category = "Experience")
	int32 XpPerLevelGrowth = 50;
	/** Надбавка тому, хто добив */
	UPROPERTY(EditAnywhere, Config, Category = "Experience")
	float XpFinisherBonus = 0.2f;
	UPROPERTY(EditAnywhere, Config, Category = "Experience")
	float LevelHealth = 4.f;
	UPROPERTY(EditAnywhere, Config, Category = "Experience")
	float LevelDamage = 0.02f;

	// ----- Відлуння -----

	/** Скільки разів можна взяти те саме відлуння */
	UPROPERTY(EditAnywhere, Config, Category = "Echoes")
	int32 EchoMaxStacks = 3;
	UPROPERTY(EditAnywhere, Config, Category = "Echoes")
	float EchoDamage = 0.12f;
	UPROPERTY(EditAnywhere, Config, Category = "Echoes")
	float EchoHealth = 20.f;
	UPROPERTY(EditAnywhere, Config, Category = "Echoes")
	float EchoStamina = 30.f;
	UPROPERTY(EditAnywhere, Config, Category = "Echoes")
	float EchoHealOnKill = 4.f;
	UPROPERTY(EditAnywhere, Config, Category = "Echoes")
	float EchoSkill = 0.25f;
	UPROPERTY(EditAnywhere, Config, Category = "Echoes")
	float EchoResource = 0.35f;
	/** Повторний афікс робить стан сильнішим на цю частку */
	UPROPERTY(EditAnywhere, Config, Category = "Echoes")
	float EchoAffixStack = 0.4f;

	// ----- Витривалість, ухилення, блок -----

	UPROPERTY(EditAnywhere, Config, Category = "Stamina")
	float StaminaRegen = 22.f;
	UPROPERTY(EditAnywhere, Config, Category = "Stamina")
	float StaminaDelay = 0.8f;
	UPROPERTY(EditAnywhere, Config, Category = "Stamina")
	float DodgeCost = 25.f;
	UPROPERTY(EditAnywhere, Config, Category = "Stamina")
	float DodgeSpeed = 1400.f;
	UPROPERTY(EditAnywhere, Config, Category = "Stamina")
	float DodgeTime = 0.28f;
	UPROPERTY(EditAnywhere, Config, Category = "Stamina")
	float DodgeCooldown = 0.45f;
	/** Скільки витривалості коштує одиниця заблокованої шкоди */
	UPROPERTY(EditAnywhere, Config, Category = "Stamina")
	float BlockCostPerDamage = 1.4f;
	UPROPERTY(EditAnywhere, Config, Category = "Stamina")
	float BlockBrokenStun = 1.2f;
	UPROPERTY(EditAnywhere, Config, Category = "Stamina")
	float AttackSpeed = 0.45f;

	/** Швидкість руху в блоці */
	UPROPERTY(Config, EditAnywhere, Category = "Stamina")
	float BlockSpeed = 0.45f;

	// ----- Лампада (ціль «донести») -----

	/** Швидкість того, хто несе */
	UPROPERTY(Config, EditAnywhere, Category = "Lantern")
	float CarrySpeed = 0.75f;
	/** У цьому колі розбиті лати не збираються, а тіні не зникають */
	UPROPERTY(Config, EditAnywhere, Category = "Lantern")
	float LanternRadius = 700.f;
	/** Скільки секунд ядро витримує світло */
	UPROPERTY(Config, EditAnywhere, Category = "Lantern")
	float LanternCoreTime = 1.2f;

	// ----- Каэль: коса -----

	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float ThrowDamage = 35.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float ThrowSpeed = 2800.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float ThrowRange = 2500.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float MineDamage = 40.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float MineRadius = 260.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float RecallDamage = 15.f;
	/** Далі від господаря коса повертається сама */
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float ScytheMaxDistance = 4000.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float ScytheMaxTime = 25.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float EnergyPerHit = 6.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float EnergyPerFistHit = 12.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float OverloadCost = 50.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float OverloadDamage = 80.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float OverloadRadius = 350.f;

	/** Влучання кинутою косою */
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float EnergyPerThrowHit = 10.f;

	// ----- Каэль: насичення коси енергією -----

	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float InfuseCost = 40.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float InfuseTime = 8.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float InfuseDamage = 0.3f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael")
	float InfuseReach = 1.2f;

	// ----- Каэль: спритність -----

	/** Наскільки Каэль швидший за Наомі */
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float KaelSpeed = 1.15f;
	/** Частка швидкості, яка лишається під час удару косою */
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float KaelAttackSpeed = 0.8f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float KaelDodgeCooldown = 0.2f;
	/** Частка гравітації під час удару в повітрі */
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float AirAttackGravity = 0.35f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float PlungeSpeed = 2400.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float PlungeDamage = 35.f;
	/** Надбавка за падіння з 10 м. Нижче менше, вище не росте */
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float PlungeHeightBonus = 0.6f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float PlungeRadius = 300.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float PlungeStun = 0.8f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float PlungeCooldown = 2.f;
	/** Крок крізь портал до коси: витривалість, шкода й оглушення того, в кому вона застрягла */
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float StepCost = 35.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float StepDamage = 15.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float StepStun = 0.4f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float StepInvulnerable = 0.15f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float StepCooldown = 8.f;
	/** Далі портал не дістає */
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float StepRange = 1500.f;
	/** Далі ворога не притягує */
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float PullDistance = 1800.f;
	/** Ухилення в останню мить і відбитий удар: енергія і сильніший наступний удар */
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float PerfectEnergy = 15.f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float CounterDamage = 0.5f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float CounterTime = 2.f;
	/** Блок, піднятий так близько до удару, відбиває його безкоштовно */
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float ParryWindow = 0.25f;
	UPROPERTY(EditAnywhere, Config, Category = "Kael agility")
	float ParryStun = 1.f;

	// ----- Каэль: прокляття і голод -----

	UPROPERTY(EditAnywhere, Config, Category = "Curse")
	float CursePerHit = 3.f;
	UPROPERTY(EditAnywhere, Config, Category = "Curse")
	float CursePerThrow = 6.f;
	UPROPERTY(EditAnywhere, Config, Category = "Curse")
	float CursePerOverload = 18.f;
	/** Через скільки секунд без коси прокляття починає спадати */
	UPROPERTY(EditAnywhere, Config, Category = "Curse")
	float CurseDelay = 4.f;
	UPROPERTY(EditAnywhere, Config, Category = "Curse")
	float CurseDecay = 5.f;
	/** Надбавка до шкоди при повній шкалі */
	UPROPERTY(EditAnywhere, Config, Category = "Curse")
	float CurseDamage = 0.3f;
	/** Від цієї позначки тіло слухається гірше */
	UPROPERTY(EditAnywhere, Config, Category = "Curse")
	float CurseDanger = 75.f;
	UPROPERTY(EditAnywhere, Config, Category = "Curse")
	int32 HungerKills = 3;
	UPROPERTY(EditAnywhere, Config, Category = "Curse")
	float HungerWindow = 7.f;
	UPROPERTY(EditAnywhere, Config, Category = "Curse")
	float HungerDuration = 6.f;
	UPROPERTY(EditAnywhere, Config, Category = "Curse")
	float HungerDamage = 0.3f;

	// ----- Поглинуті сили -----

	UPROPERTY(EditAnywhere, Config, Category = "Absorbed")
	float WaveCost = 25.f;
	UPROPERTY(EditAnywhere, Config, Category = "Absorbed")
	float WaveDamage = 35.f;
	UPROPERTY(EditAnywhere, Config, Category = "Absorbed")
	float WaveRange = 1000.f;
	UPROPERTY(EditAnywhere, Config, Category = "Absorbed")
	float WaveCooldown = 6.f;
	UPROPERTY(EditAnywhere, Config, Category = "Absorbed")
	float ShadowDashCost = 20.f;
	/** Шкода всім, крізь кого Каэль пройшов */
	UPROPERTY(EditAnywhere, Config, Category = "Absorbed")
	float ShadowDashDamage = 15.f;
	UPROPERTY(EditAnywhere, Config, Category = "Absorbed")
	float ShadowDashRange = 650.f;
	UPROPERTY(EditAnywhere, Config, Category = "Absorbed")
	float ShadowDashCooldown = 8.f;
	/** Удар із завіси сильніший у стільки разів */
	UPROPERTY(EditAnywhere, Config, Category = "Absorbed")
	float VeilAmbush = 1.5f;

	// ----- Наомі -----

	UPROPERTY(EditAnywhere, Config, Category = "Naomi")
	float ManaRegen = 7.f;
	/** Пауза після помилки в комбінації */
	UPROPERTY(EditAnywhere, Config, Category = "Naomi")
	float CastMistakePause = 0.6f;
	/** Через скільки секунд без руни введення скидається */
	UPROPERTY(EditAnywhere, Config, Category = "Naomi")
	float CastTimeout = 2.5f;
};
