// Базовий ворог: стати беруться з UigruliaEnemyData, тактику загону вирішує UigruliaSquadSubsystem.
// Тут тільки виконання наказів: рух, удар з телеграфом, розпад на ядро і смерть. Логіка лише на сервері

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "igruliaStatus.h"
#include "igruliaEnemy.generated.h"

class UAbilitySystemComponent;
class UigruliaAttributeSet;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UigruliaEnemyData;
class AigruliaCharacter;
class AigruliaPlayerState;
class AAIController;
class UBaseGeneratedNavLinksProxy;
struct FGameplayTagContainer;
struct FigruliaEnemyAttack;
struct FOnAttributeChangeData;

/** Фаза дії (реплікується, щоб клієнти бачили телеграф) */
UENUM()
enum class EigruliaAttackPhase : uint8
{
	Idle,
	Signal,		// сигнал загону: підняв меч, зараз буде натиск
	Windup,		// підготовка: ворог світиться й заносить меч, гравець встигає відійти
	Strike,		// удар
	Recover,	// відкритий після подвійного удару
	Ritual,		// праведник піднімає полеглого: будь-яка шкода перериває
	Stunned,	// збитий: праведник під час ритуалу, асасин у мить появи
	Vanish,		// асасин розчинився в тіні: не видно і не влучити
	Emerge,		// асасин виходить за спиною: видно очі, удар зараз збиває його
	Special		// особлива дія боса: стоїть і робить її до кінця
};

UENUM()
enum class EigruliaEnemyLife : uint8
{
	Active,
	Broken,	// обладунок розсипався, видно ядро: один удар добиває
	Dead
};

UCLASS()
class AigruliaEnemy : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AigruliaEnemy(const FObjectInitializer& ObjectInitializer);

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	bool IsBroken() const { return Life == EigruliaEnemyLife::Broken; }
	bool IsDead() const { return Life == EigruliaEnemyLife::Dead; }

	/** Дані ворога. Якщо не задані, діють значення за замовчуванням (мечник) */
	const UigruliaEnemyData* GetData() const;

	/** Задати до завершення спавну (SpawnActorDeferred) */
	void SetData(UigruliaEnemyData* NewData) { EnemyData = NewData; }

	// ----- Для анімації (на всіх машинах) -----

	EigruliaAttackPhase GetAttackPhase() const { return AttackPhase; }
	float GetPhaseDuration() const { return PhaseDuration; }
	int32 GetAttackIndex() const { return AttackIndex; }

	/** Де щит відносно центру ворога: за нього тримається ліва рука */
	FVector GetShieldOffset() const { return ShieldOffset; }

	EigruliaAffix GetAffix() const { return Affix; }
	const UigruliaStatusComponent* GetStatus() const { return Status; }
	bool IsElite() const;

	/** Сервер: збити дію й оглушити (шок, замороження) */
	void Stun(float Duration);

	/** Сервер: Каэль відбив його удар */
	virtual void HandleParried();

	/** Чи достає сюди ворог, прив'язаний до свого місця */
	bool IsInLeash(const FVector& Location) const;
	FVector GetHome() const { return Home; }

	// ----- Для координатора загону (тільки сервер) -----

	bool CanFight() const { return Life == EigruliaEnemyLife::Active; }
	bool IsAlerted() const { return bAlerted; }
	void SetAlerted() { bAlerted = true; }
	bool IsCooldownReady(float Extra = 0.f) const { return CooldownRemaining <= -Extra; }

	/** Отримав наказ бити і ще не закінчив */
	bool IsAttacking() const;

	/** Зайнятий дією, яку не можна перебивати наказом «тримай позицію» */
	bool IsBusy() const { return IsAttacking() || AttackPhase != EigruliaAttackPhase::Idle; }

	AigruliaCharacter* GetTarget() const { return Target; }
	void SetTarget(AigruliaCharacter* NewTarget) { Target = NewTarget; }

	void OrderIdle();
	void OrderHold(const FVector& Location);
	void OrderRetreat(const FVector& Location);
	void OrderAttack(float Delay, bool bInFeint);
	void BeginSignal(float Duration);

	/** Лучник: постріл після натягування лука */
	void OrderShoot(float Delay);

	bool IsRanged() const;
	bool HasShield() const;
	bool IsLeaping() const { return bLeaping; }

	// ----- Тіньовий асасин -----

	bool IsShadow() const;
	bool IsVanished() const { return AttackPhase == EigruliaAttackPhase::Vanish; }

	/** Зникнути, щоб вийти за спиною найсамотнішого гравця */
	void BeginVanish();

	// ----- Праведник -----

	bool IsPriest() const;
	bool IsRitualReady() const { return RitualCooldownRemaining <= 0.f; }
	AigruliaEnemy* GetRitualTarget() const { return AttackPhase == EigruliaAttackPhase::Ritual ? RitualTarget.Get() : nullptr; }
	void BeginRitual(AigruliaEnemy* Core);

	/** Впав остаточно, але праведник ще може його підняти */
	bool AwaitsPriest() const { return Life == EigruliaEnemyLife::Broken && bFinalCore; }

	/** Лучник: скільки вже вистрілив з цієї позиції */
	int32 GetShotsFired() const { return ShotsFired; }
	void ResetShots() { ShotsFired = 0; }

	/** Стрибок по дузі на інший рівень (викликає навігація) */
	void LeapTo(const FVector& Dest, UBaseGeneratedNavLinksProxy* Link);

	/** Множник шкоди з урахуванням типу і щита */
	virtual float GetIncomingDamageScale(const FGameplayTagContainer& Types, const UAbilitySystemComponent* Attacker);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	virtual void Landed(const FHitResult& Hit) override;

	UPROPERTY(EditAnywhere, ReplicatedUsing = OnRep_EnemyData, Category = "Enemy")
	TObjectPtr<UigruliaEnemyData> EnemyData;

	UFUNCTION()
	void OnRep_EnemyData();

	/** Через скільки секунд тіло зникає */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	float CorpseLifeSpan = 3.f;

	// ----- Тимчасовий вигляд (поки немає моделі) -----

	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<USceneComponent> SwordPivot;

	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> SwordMesh;

	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> CoreMesh;

	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> ShieldMesh;

	/** Лінія прицілу лучника: видно, в кого він цілиться */
	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> AimLine;

	/** Очі асасина: видно ще до того, як з'явиться він сам */
	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> EyeLeft;

	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> EyeRight;

	/** Другий кинджал */
	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> OffhandMesh;

	/** Гарда меча, лезо алебарди, друге плече лука або куля на посоху */
	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> WeaponPart;

	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> HeadPart;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;

	/** Світіння поверх моделі */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> GlowMaterial;

	/** Модель є, і циліндр не потрібен */
	bool HasModel() const;

	/** Поставити модель, зброю і шолом з даних ворога */
	void ApplyModel();

	/** Обладунок розсипається: модель падає як лялька */
	void Collapse();

	/** Обладунок збирається назад з того місця, де лежав */
	void Rise();

	bool bCollapsed = false;
	FVector ShieldOffset = FVector::ZeroVector;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ShieldMaterial;

	// ----- GAS -----

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UigruliaAttributeSet> AttributeSet;

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UigruliaStatusComponent> Status;

	// ----- Реплікований стан -----

	UPROPERTY(ReplicatedUsing = OnRep_AttackPhase)
	EigruliaAffix Affix = EigruliaAffix::None;

	UPROPERTY(ReplicatedUsing = OnRep_Life)
	EigruliaEnemyLife Life = EigruliaEnemyLife::Active;

	UPROPERTY(ReplicatedUsing = OnRep_AttackPhase)
	EigruliaAttackPhase AttackPhase = EigruliaAttackPhase::Idle;

	/** Скільки триває фаза: анімація підганяється під цей час */
	UPROPERTY(Replicated)
	float PhaseDuration = 0.f;

	UFUNCTION()
	void OnRep_Life();

	UFUNCTION()
	void OnRep_AttackPhase();

	/** Вигляд під поточний стан (на всіх машинах) */
	virtual void UpdateVisuals();

	/** Світіння, коли нічого не робить. Колір тіла = без світіння */
	virtual FLinearColor GetRestColor() const;

	/** Яка атака йде зараз: 0 = основна, далі ExtraAttacks */
	UPROPERTY(Replicated)
	uint8 AttackIndex = 0;

	/** Ціль потрібна клієнтам для лінії прицілу */
	UPROPERTY(Replicated)
	TObjectPtr<AigruliaCharacter> Target;

	/** Щит зупинив удар: спалах на всіх машинах */
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_ShieldBlocked();

	/** Кого піднімає праведник (клієнтам для променя) */
	UPROPERTY(Replicated)
	TObjectPtr<AigruliaEnemy> RitualTarget;

	void UpdateAimLine();

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> AimMaterial;

	float ShieldFlash = 0.f;
	EigruliaAttackPhase LastSeenPhase = EigruliaAttackPhase::Idle;

	/** Сховати або показати все тіло, прибрати зіткнення, поки асасин у тіні */
	void UpdateShadow();

	// ----- Сервер -----

	/** Де з'явився: місце, до якого прив'язаний */
	FVector Home = FVector::ZeroVector;
	bool bLungeHit = true;
	TWeakObjectPtr<AActor> SlamRing;

	bool bAlerted = false;
	bool bAttackOrdered = false;
	bool bFeint = false;
	/** Клієнтам потрібен для телеграфу другої хвилі */
	UPROPERTY(Replicated)
	bool bSecondStrike = false;

	/** Який удар серії йде зараз */
	int32 ComboStep = 0;

	/** Остання шкода була від стану (горіння), а не від удару */
	bool bLastHitFromStatus = false;

	/** Коли кожна атака знову доступна (час світу) */
	TMap<int32, double> AttackReadyTime;

	/** Хто останній завдав шкоди: йому надбавка досвіду */
	TWeakObjectPtr<AigruliaPlayerState> LastAttacker;
	bool bCoreVulnerable = false;
	bool bShootOrdered = false;
	bool bFinalCore = false;
	bool bRevivedByPriest = false;
	float RitualCooldownRemaining = 0.f;
	bool bLeaping = false;
	int32 ShotsFired = 0;
	float LeapTime = 0.f;
	float StuckTime = 0.f;
	FVector LastMoveGoal = FVector::ZeroVector;
	TWeakObjectPtr<UBaseGeneratedNavLinksProxy> LeapLink;
	int32 ReassemblesUsed = 0;

	float PhaseTimeRemaining = 0.f;
	float CooldownRemaining = 0.f;
	float AttackDelay = 0.f;
	float ApproachTimeRemaining = 0.f;
	float RepathTimer = 0.f;
	float BrokenTime = 0.f;

	void TickBroken(float DeltaSeconds);
	void TickApproach(float DeltaSeconds);
	virtual void OnHealthChanged(const FOnAttributeChangeData& Data);

	/** Особливу дію завершено */
	virtual void EndSpecial();
	virtual bool IsAttackAllowed(const FigruliaEnemyAttack& Attack) const;
	void DoSlam(const FigruliaEnemyAttack& Attack);

	/** Оглушити навіть еліту */
	void ForceStun(float Duration);
	void Break();
	void Reassemble();
	void TickRitual();

	/** Вийти з тіні за спиною цілі */
	void Emerge();

	/** Відскочити від цілі після серії */
	void LeapBack();
	virtual void Die();

	/** Скинути наказ атаки і поточну дію */
	void ResetAction(float Cooldown);
	void SetAttackPhase(EigruliaAttackPhase NewPhase, float Duration);
	void FaceTarget(float DeltaSeconds);
	void DoStrike();
	void DoShoot();
	void EndLeap();

	/** Застряг на краю поза навігацією: перестрибує на найближче нормальне місце */
	void CheckStuck(float DeltaSeconds);

	/** Атака як єдина структура: 0 = основна, далі ExtraAttacks */
	FigruliaEnemyAttack GetAttack(int32 Index) const;

	/** Вибрати атаку за відстанню до цілі. -1 = ще далеко */
	int32 ChooseAttack(float Distance) const;
	bool IsShieldUp() const;

	AAIController* GetAI() const;
	void StopMoving();

	/** Рухатися обличчям до цілі (true) чи обличчям за напрямком руху (false) */
	void SetStrafing(bool bStrafe);
	void MoveTo(const FVector& Location, float Speed);
};
