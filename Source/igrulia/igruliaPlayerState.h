// PlayerState гравця: тут живе GAS (ASC і атрибути), щоб стан переживав смерть тіла і перехід між картами

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "AbilitySystemInterface.h"
#include "igruliaPlayerState.generated.h"

class UAbilitySystemComponent;
class UigruliaAttributeSet;
class UGameplayAbility;
class UGameplayEffect;
struct FOnAttributeChangeData;

UCLASS()
class AigruliaPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AigruliaPlayerState();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintPure, Category = "Abilities")
	const UigruliaAttributeSet* GetAttributeSet() const { return AttributeSet; }

	/** Сервер: один раз видає навички, стартові атрибути й тег команди */
	void InitializeAbilitySystem();

	/** Сервер: повне HP (для відродження) */
	void RestoreFullHealth();

protected:
	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UigruliaAttributeSet> AttributeSet;

	/** Навички, які гравець має з початку */
	UPROPERTY(EditDefaultsOnly, Category = "Abilities")
	TArray<TSubclassOf<UGameplayAbility>> StartupAbilities;

	/** Ефект зі стартовими значеннями атрибутів (можна замінити Blueprint-нащадком з іншими числами) */
	UPROPERTY(EditDefaultsOnly, Category = "Abilities")
	TSubclassOf<UGameplayEffect> InitStatsEffect;

	bool bAbilitySystemInitialized = false;

	/** Сервер: передає зміну HP поточному тілу гравця */
	void OnHealthChanged(const FOnAttributeChangeData& Data);
};
