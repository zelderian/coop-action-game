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
