// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "Logging/LogMacros.h"
#include "igruliaEcho.h"
#include "igruliaGA_BasicAttack.h"
#include "igruliaCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UAbilitySystemComponent;
class UigruliaAttributeSet;
class AigruliaPlayerState;
class UigruliaKaelComponent;
class UigruliaNaomiComponent;
class UigruliaStatusComponent;
struct FGameplayTagContainer;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/** Стан життя гравця */
UENUM(BlueprintType)
enum class EigruliaLifeState : uint8
{
	Alive,
	Downed,	// нокаут: повзе, чекає на напарника, таймер кровотечі
	Dead	// остаточна смерть: тіло лежить, гравець дивиться очима напарника
};

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 *  + Gameplay Ability System (GAS)
 */
UCLASS(abstract)
class AigruliaCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;

protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

public:

	/** Constructor */
	AigruliaCharacter(const FObjectInitializer& ObjectInitializer);

	/** Сервер: гравець зараз б'є, піднімає напарника або в повітрі. Зручна мить для лучника */
	bool IsVulnerableMoment() const;

	/** IAbilitySystemInterface: GAS живе в PlayerState, персонаж лише тіло (аватар) */
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintPure, Category="Abilities")
	const UigruliaAttributeSet* GetAttributeSet() const;

	/** ТИМЧАСОВО: команда TestDamage завдає 25 шкоди собі через справжній ефект GE_Damage (прибрати, коли з'являться вороги) */
	UFUNCTION(Exec)
	void TestDamage();

	UFUNCTION(Server, Reliable)
	void Server_TestDamage();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	// ----- Герой -----

	/** Герой записаний у PlayerState, тіло однакове для всіх */
	EigruliaHero GetHero() const;
	UigruliaKaelComponent* GetKael() const { return Kael; }
	UigruliaNaomiComponent* GetNaomi() const { return Naomi; }
	const UigruliaStatusComponent* GetStatus() const { return Status; }

	/** Зброя і колір під поточного героя (на всіх машинах) */
	void ApplyHero();

	// ----- Бій -----

	/** Живий, не оглушений і руки вільні */
	bool CanAct() const { return IsAlive() && !bStunned && !bCarrying; }
	bool IsStunned() const { return bStunned; }

	/** Несе лампаду: повільний, не б'ється і не ухиляється */
	bool IsCarrying() const { return bCarrying; }
	void SetCarrying(bool bCarry) { bCarrying = bCarry; }
	/** Тіньова завіса Наомі: вороги не бачать. Власний удар її знімає, зате він сильніший */
	bool IsVeiled() const { return bVeiled; }
	void SetVeil(float Duration);

	float GetStamina() const;

	/** Стани, блок, оглушення (на всіх машинах) */
	float GetSpeedScale() const;

	/** Точка під прицілом. Камеру знає тільки сам гравець, тому точку він передає серверу */
	FVector GetAimPoint() const;

	/** Який удар зараз: комбо Каэля або посох Наомі */
	FigruliaAttackMove NextAttackMove();

	// Сервер
	void HandleAttackHits(int32 Count);
	void HandleDodge();
	void MakeInvulnerable(float Duration);

	/** Сам гравець: перервати удар (сервер дізнається через GAS) */
	void InterruptAttack();
	bool IsAttackActive() const;
	void SpendStamina(float Amount);
	void Stun(float Duration);
	float GetIncomingDamageScale(const FGameplayTagContainer& Types, const UAbilitySystemComponent* Attacker, float Damage);

	// ----- Стан життя -----

	UFUNCTION(BlueprintPure, Category="Life")
	EigruliaLifeState GetLifeState() const { return LifeState; }

	UFUNCTION(BlueprintPure, Category="Life")
	bool IsAlive() const { return LifeState == EigruliaLifeState::Alive; }

	UFUNCTION(BlueprintPure, Category="Life")
	bool IsDowned() const { return LifeState == EigruliaLifeState::Downed; }

	float GetBleedOutRemaining() const { return BleedOutRemaining; }
	float GetReviveProgress() const { return ReviveProgress; }
	float GetReviveDuration() const { return ReviveDuration; }
	float GetReviveRadius() const { return ReviveRadius; }
	/** Сервер: чи піднімає зараз напарника */
	bool IsReviving() const { return ReviveTarget != nullptr; }
	bool IsBeingRevived() const { return CurrentReviver != nullptr; }
	APlayerState* GetDeadOwnerState() const { return DeadOwnerState; }

	/** Сервер: реакція на зміну HP (викликає PlayerState) */
	void HandleHealthChanged(float OldValue, float NewValue);

	/** Сервер: шкода по гравцю в нокауті скорочує таймер кровотечі (викликає AttributeSet) */
	void HandleDamageWhileDowned(float Damage);

	/** Сервер: підняти з нокауту (напарник або налагоджувальна команда) */
	void ReviveFromDowned();

protected:

	// ----- Налаштування нокауту (числа підбираємо на тестах) -----

	/** Скільки секунд гравець у нокауті, поки не помре остаточно */
	UPROPERTY(EditDefaultsOnly, Category="Life")
	float BleedOutDuration = 30.f;

	/** На скільки секунд скорочується таймер за 1 одиницю шкоди в нокауті */
	UPROPERTY(EditDefaultsOnly, Category="Life")
	float BleedOutSecondsPerDamage = 0.2f;

	/** Скільки секунд напарник має утримувати кнопку */
	UPROPERTY(EditDefaultsOnly, Category="Life")
	float ReviveDuration = 3.f;

	/** На якій відстані можна піднімати (см) */
	UPROPERTY(EditDefaultsOnly, Category="Life")
	float ReviveRadius = 200.f;

	/** Частка HP після підйому */
	UPROPERTY(EditDefaultsOnly, Category="Life", meta=(ClampMin="0.05", ClampMax="1.0"))
	float ReviveHealthFraction = 0.3f;

	/** Швидкість повзання в нокауті */
	UPROPERTY(EditDefaultsOnly, Category="Life")
	float DownedWalkSpeed = 120.f;

	// ----- Реплікований стан -----

	UPROPERTY(ReplicatedUsing = OnRep_LifeState)
	EigruliaLifeState LifeState = EigruliaLifeState::Alive;

	UPROPERTY(Replicated)
	float BleedOutRemaining = 0.f;

	UPROPERTY(Replicated)
	float ReviveProgress = 0.f;

	/** Хто зараз піднімає цього гравця */
	UPROPERTY(Replicated)
	TObjectPtr<AigruliaCharacter> CurrentReviver;

	/** Сервер: кого піднімає цей гравець */
	UPROPERTY()
	TObjectPtr<AigruliaCharacter> ReviveTarget;

	/** Сервер: чий це труп (для майбутнього відродження з остаточної смерті) */
	UPROPERTY()
	TObjectPtr<APlayerState> DeadOwnerState;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hero")
	TObjectPtr<UigruliaKaelComponent> Kael;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hero")
	TObjectPtr<UigruliaNaomiComponent> Naomi;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Hero")
	TObjectPtr<UigruliaStatusComponent> Status;

	UPROPERTY(Replicated)
	bool bStunned = false;

	UPROPERTY(Replicated)
	bool bCarrying = false;

	UPROPERTY(ReplicatedUsing = OnRep_Veiled)
	bool bVeiled = false;

	UFUNCTION()
	void OnRep_Veiled();

	float VeilLeft = 0.f;
	float StunLeft = 0.f;
	float StaminaQuiet = 0.f;
	double InvulnerableUntil = -1.0;

	/** Натиснута під час удару атака спрацює одразу після нього */
	double AttackBufferedUntil = -1.0;

	/** Кнопки героїв. Читаються напряму: комбінації рун потребують WASD, які зайняті рухом */
	void TickInput();

	float DefaultWalkSpeed = 500.f;
	int32 DefaultJumpMaxCount = 2;

	UFUNCTION()
	void OnRep_LifeState();

	/** Застосувати рух, колізію і рэгдол під поточний стан (на всіх машинах) */
	void ApplyLifeStateVisuals();

	/** Сервер: перейти в нокаут */
	void EnterDowned();

	/** Сервер: остаточна смерть */
	void Die();

	/** Сервер: сповістити GameMode, що змінився стан (перевірка поразки) */
	void NotifyLifeStateChanged();

	/** Сервер: знайти найближчого напарника в нокауті */
	AigruliaCharacter* FindDownedAllyInRange() const;

	/** Сервер: припинити підйом, який веде цей гравець */
	void StopReviving();

	/** Натискання кнопки атаки */
	void Attack();

	/** Утримання кнопки підйому (E) */
	void ReviveHoldStart();
	void ReviveHoldEnd();

	UFUNCTION(Server, Reliable)
	void Server_SetReviveHeld(bool bHeld);

	virtual void BeginPlay() override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual bool CanJumpInternal_Implementation() const override;

	/** Клієнт: коли прийшов PlayerState, ініціалізуємо GAS з ним */
	virtual void OnRep_PlayerState() override;

	/** Викликається на сервері, коли контролер бере персонажа під керування */
	virtual void PossessedBy(AController* NewController) override;

	/** Підключити GAS з PlayerState до цього тіла */
	void InitAbilityActorInfo();

	/** Атака і підйом: Enhanced Input, якщо дії вказані в Blueprint, інакше запасні клавіші */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* AttackAction;

	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* ReviveAction;

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};
