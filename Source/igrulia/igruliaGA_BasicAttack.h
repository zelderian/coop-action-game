// Удар героя. Який саме, вирішує герой (комбо Каэля, удар посохом Наомі).
// Перевірка влучання і шкода рахуються ТІЛЬКИ на сервері

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "igruliaGA_BasicAttack.generated.h"

class UAnimSequence;

/** Один рух серії */
USTRUCT(BlueprintType)
struct FigruliaAttackMove
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	TObjectPtr<UAnimSequence> Sequence;

	/** Секунди анімації: звідки починати і де зброя влучає */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	float AnimStart = 0.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	float AnimHit = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	float Damage = 15.f;

	/** Дальність від центру героя (см) і половина кута удару (180 = навколо себе) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	float Reach = 200.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	float HalfAngle = 60.f;

	/** Через скільки секунд влучає і скільки триває весь удар */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	float HitTime = 0.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	float Duration = 0.5f;

	/** З якого рівня рух доступний */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Move")
	int32 MinLevel = 1;
};

UCLASS()
class UigruliaGA_BasicAttack : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UigruliaGA_BasicAttack();

	virtual void ActivateAbility(
		const FGameplayAbilitySpecHandle Handle,
		const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo,
		const FGameplayEventData* TriggerEventData) override;

	/** Удар закінчився або перерваний: анімація теж зупиняється */
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
	FigruliaAttackMove Move;

	UFUNCTION()
	void OnHitMoment();

	UFUNCTION()
	void OnAttackFinished();
};
