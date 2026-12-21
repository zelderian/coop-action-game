// Стани бою: горіння, уповільнення, кровотеча, замороження, шок. Однакові для героїв і ворогів.
// Їх накладають афікси еліт, відлуння гравців і заклинання Наомі

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "igruliaStatus.generated.h"

class UAbilitySystemComponent;

UENUM(BlueprintType)
enum class EigruliaStatus : uint8
{
	None,
	Burn,
	Slow,
	Bleed,
	Freeze,
	Shock
};

/** Афікс еліти. Той самий набір гравці отримують відлуннями */
UENUM(BlueprintType)
enum class EigruliaAffix : uint8
{
	None,
	Fire,
	Frost,
	Bleed
};

/** Сила еліти, яку команда поглинає після першої перемоги. Лишається назавжди */
UENUM(BlueprintType)
enum class EigruliaAbsorb : uint8
{
	None,
	DarkWave,	// Чорний лицар: Каэль б'є хвилею, Наомі кидає широку
	Shadow		// Тіньовий асасин: Каэль іде крізь тінь, Наомі ховає союзника
};

namespace igruliaAffix
{
	EigruliaStatus GetStatus(EigruliaAffix Affix);
	FLinearColor GetColor(EigruliaAffix Affix);
	const TCHAR* GetName(EigruliaAffix Affix);
}

USTRUCT()
struct FigruliaStatusState
{
	GENERATED_BODY()

	UPROPERTY()
	EigruliaStatus Type = EigruliaStatus::None;

	// Далі тільки сервер
	float TimeLeft = 0.f;
	float NextTick = 0.f;
	float Power = 1.f;
	TWeakObjectPtr<UAbilitySystemComponent> Source;
};

UCLASS()
class UigruliaStatusComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UigruliaStatusComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Сервер. Повторне накладання оновлює час, а не складається */
	void Add(EigruliaStatus Type, UAbilitySystemComponent* Source, float Power = 1.f);
	void Clear();

	bool Has(EigruliaStatus Type) const;

	/** Множник швидкості (на всіх машинах) */
	float GetSpeedScale() const;

	/** Множник отриманої шкоди */
	float GetDamageTakenScale() const;

	/** Короткий підпис для інтерфейсу */
	FString Describe() const;

private:
	UPROPERTY(Replicated)
	TArray<FigruliaStatusState> Active;
};
