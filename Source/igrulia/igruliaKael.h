// Каэль: комбо косою й кулаками, кидок коси, блок, перевантаження, шкала прокляття і голод коси

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "igruliaGA_BasicAttack.h"
#include "igruliaStatus.h"
#include "igruliaKael.generated.h"

class AigruliaCharacter;
class AigruliaScythe;

UCLASS()
class UigruliaKaelComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UigruliaKaelComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Наступний удар серії. Рахується і в гравця, і на сервері */
	FigruliaAttackMove NextMove();

	/** Сервер: удар дістав стільки ворогів */
	void HandleHits(int32 Count);

	/** Сервер: ворог загинув від цього гравця */
	void HandleKill();

	void AddCurse(float Amount);
	void AddEnergy(float Amount);

	/** Сервер: повернути косу в руку */
	void ResetScythe();

	bool HasScythe() const;
	bool IsBlocking() const { return bBlocking; }
	float GetCurse() const { return Curse; }
	bool IsHungry() const { return bHungry; }
	float GetDamageScale() const;

	/** 1 = звичайне керування, менше = тіло слухається гірше */
	float GetControlScale() const;

	/** Сервер: блок зупиняє удар спереду. Повертає множник шкоди */
	float TryBlock(const AActor* Attacker, float Damage);

	// ----- Кнопки (викликаються в гравця) -----

	void SetBlocking(bool bBlock);

	/** Кинути косу або викликати назад */
	void ThrowOrRecall();
	void Overload();

	/** R: коротко = перевантаження, втримати = налити енергію в косу */
	void TickEnergyKey(bool bDown);

	/** Ctrl: коса далеко = крок крізь портал до неї, коса в руці й Каэль у повітрі = удар униз */
	void StepOrPlunge();

	// ----- Поглинуті сили еліт -----

	/** F: удар косою пускає хвилю темряви */
	void DarkWave();

	/** C: ривок крізь тінь, проходить крізь ворогів */
	void ShadowDash();
	float GetWaveCooldown() const { return WaveCooldownLeft; }
	float GetShadowCooldown() const { return ShadowCooldownLeft; }

	// ----- Сервер: події тіла -----

	void HandleDodge();
	void HandleEvade(const AActor* Attacker);
	void HandlePlungeLanded();

	bool IsInfused() const { return InfusedLeft > 0.f; }
	float GetInfusedLeft() const { return InfusedLeft; }
	float GetStepCooldown() const { return StepCooldownLeft; }
	bool IsScytheInStepRange() const;
	float GetPlungeCooldown() const;

	/** Напис на екрані власника ("PARRY" тощо), порожній = нічого */
	FString GetCallout() const;

	/** Сервер. Герой змінився: видати або прибрати косу */
	void Refresh();

protected:
	/** Серія ударів косою. Новий рух = новий рядок, код не змінюється */
	UPROPERTY(EditDefaultsOnly, Category = "Kael")
	TArray<FigruliaAttackMove> ScytheMoves;

	/** Без коси: слабкі швидкі удари, зате більше енергії */
	UPROPERTY(EditDefaultsOnly, Category = "Kael")
	TArray<FigruliaAttackMove> FistMoves;

	/** Удар з ривка і удари в повітрі */
	UPROPERTY(EditDefaultsOnly, Category = "Kael")
	FigruliaAttackMove DashMove;
	UPROPERTY(EditDefaultsOnly, Category = "Kael")
	TArray<FigruliaAttackMove> AirMoves;

	UPROPERTY(EditDefaultsOnly, Category = "Kael")
	TObjectPtr<UAnimSequence> ThrowAnim;
	UPROPERTY(EditDefaultsOnly, Category = "Kael")
	TObjectPtr<UAnimSequence> PlungeAnim;

	/** Скільки часу після удару серія ще триває (с) */
	UPROPERTY(EditDefaultsOnly, Category = "Kael")
	float ComboWindow = 0.7f;

	UPROPERTY(Replicated)
	TObjectPtr<AigruliaScythe> Scythe;

	/** Власник ставить сам, без затримки мережі */
	UPROPERTY(Replicated)
	bool bBlocking = false;

	UPROPERTY(Replicated)
	float Curse = 0.f;

	UPROPERTY(Replicated)
	bool bHungry = false;

	/** Скільки ще коса насичена енергією (с) */
	UPROPERTY(Replicated)
	float InfusedLeft = 0.f;

	UPROPERTY(Replicated)
	float StepCooldownLeft = 0.f;

	UPROPERTY(Replicated)
	float WaveCooldownLeft = 0.f;

	UPROPERTY(Replicated)
	float ShadowCooldownLeft = 0.f;

	// Сам гравець
	float EnergyKeyHeld = 0.f;
	bool bEnergyKeyUsed = false;
	double PlungeReady = 0.0;
	FString Callout;
	double CalloutEnds = 0.0;

	// Сервер
	double BlockStarted = -10.0;
	double BlockEnded = -10.0;
	double CounterUntil = -1.0;
	double PlungeLandReady = 0.0;
	bool bEvadeRewarded = false;
	bool bWasPlunging = false;
	float PlungeFromZ = 0.f;

	int32 AirStep = 0;
	int32 ComboStep = 0;
	bool bComboScythe = true;
	double ComboEnds = 0.0;

	float CurseQuiet = 0.f;
	float HungerLeft = 0.f;
	TArray<double> KillTimes;

	AigruliaCharacter* GetHero() const;

	UFUNCTION(Server, Reliable)
	void Server_SetBlocking(bool bBlock);

	UFUNCTION(Server, Reliable)
	void Server_ThrowOrRecall(FVector_NetQuantize AimPoint);

	UFUNCTION(Server, Reliable)
	void Server_Overload();

	UFUNCTION(Server, Reliable)
	void Server_Infuse();

	UFUNCTION(Server, Reliable)
	void Server_StepToScythe();

	UFUNCTION(Server, Reliable)
	void Server_DarkWave(FVector_NetQuantize AimPoint);

	UFUNCTION(Server, Reliable)
	void Server_ShadowDash(FVector_NetQuantizeNormal Direction);

	/** Вистачає енергії, сила відкрита і герой може діяти */
	bool CanUsePower(EigruliaAbsorb Power, float Cost, float Cooldown) const;

	/** Прийоми поза GAS: анімація на всіх машинах */
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_Play(UAnimSequence* Sequence, float Start, float Rate);

	UFUNCTION(Client, Reliable)
	void Client_Callout(const FString& Text);

	/** Куди стати біля коси. false = місця немає */
	bool FindStepSpot(FVector& OutLocation) const;
};
