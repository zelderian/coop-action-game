// Ворог-мечник: ШІ тільки на сервері, ціль серед усіх гравців, атака з телеграфом

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "igruliaEnemy.generated.h"

class UAbilitySystemComponent;
class UigruliaAttributeSet;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
struct FOnAttributeChangeData;

/** Фаза атаки (реплікується, щоб клієнти бачили телеграф) */
UENUM()
enum class EigruliaAttackPhase : uint8
{
	Idle,
	Windup,	// підготовка: ворог світиться й заносить меч, гравець встигає відійти
	Strike	// удар
};

UCLASS()
class AigruliaEnemy : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AigruliaEnemy();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	bool IsDead() const { return bDead; }

protected:
	virtual void BeginPlay() override;

	// ----- Тимчасовий вигляд (поки немає моделі) -----

	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<USceneComponent> SwordPivot;

	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> SwordMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;

	// ----- GAS -----

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UigruliaAttributeSet> AttributeSet;

	// ----- Налаштування (числа підбираємо на тестах) -----

	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	float MaxHealth = 60.f;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	float AttackDamage = 15.f;

	/** На якій відстані ворог починає атаку (см) */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	float AttackRange = 180.f;

	/** Радіус сфери удару (см) */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	float AttackRadius = 90.f;

	/** Тривалість телеграфу (с) */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	float WindupTime = 0.7f;

	/** Пауза між атаками (с) */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	float AttackCooldown = 1.5f;

	/** Швидкість ходьби */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	float WalkSpeed = 350.f;

	/** Через скільки секунд тіло зникає */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	float CorpseLifeSpan = 3.f;

	// ----- Стан -----

	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bDead = false;

	UPROPERTY(ReplicatedUsing = OnRep_AttackPhase)
	EigruliaAttackPhase AttackPhase = EigruliaAttackPhase::Idle;

	/** Сервер: поточна ціль */
	UPROPERTY()
	TObjectPtr<APawn> Target;

	float PhaseTimeRemaining = 0.f;
	float CooldownRemaining = 0.f;
	float RetargetTimer = 0.f;

	UFUNCTION()
	void OnRep_Dead();

	UFUNCTION()
	void OnRep_AttackPhase();

	/** Колір і положення меча під фазу атаки (на всіх машинах) */
	void UpdateAttackVisuals();

	/** Сервер */
	void OnHealthChanged(const FOnAttributeChangeData& Data);
	void Die();
	APawn* FindTarget() const;
	void SetAttackPhase(EigruliaAttackPhase NewPhase, float Duration);
	void FaceTarget(float DeltaSeconds);
	void DoStrike();
};
