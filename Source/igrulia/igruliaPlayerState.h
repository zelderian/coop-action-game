// PlayerState гравця: тут живе GAS (ASC і атрибути), герой, рівень і відлуння,
// щоб стан переживав смерть тіла і перехід між картами

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "AbilitySystemInterface.h"
#include "igruliaEcho.h"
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
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "Abilities")
	const UigruliaAttributeSet* GetAttributeSet() const { return AttributeSet; }

	/** Сервер: один раз видає навички, стартові атрибути й тег команди */
	void InitializeAbilitySystem();

	/** Сервер: перехід на нову карту, стан іде в новий PlayerState */
	virtual void CopyProperties(APlayerState* PlayerState) override;

	/** Сервер: повне HP (для відродження) */
	void RestoreFullHealth();

	// ----- Герой -----

	EigruliaHero GetHero() const { return Hero; }
	void SetHero(EigruliaHero NewHero);

	// ----- Рівень і досвід -----

	int32 GetLevel() const { return Level; }
	int32 GetXp() const { return Xp; }
	int32 GetXpToNext() const;
	int32 GetSkillPoints() const { return SkillPoints; }
	void AddXp(int32 Amount);

	// ----- Відлуння -----

	int32 GetEchoStacks(EigruliaEcho Echo) const;
	const TArray<EigruliaEcho>& GetEchoes() const { return Echoes; }
	const TArray<EigruliaEcho>& GetOffer() const { return Offer; }

	/** Сервер: запропонувати вибір після перемоги над елітою. Перший варіант завжди її афікс */
	void QueueEchoOffer(EigruliaAffix EliteAffix);

	UFUNCTION(Server, Reliable)
	void Server_ChooseEcho(int32 Index);

	// ----- Поглинуті сили еліт (назавжди) -----

	bool HasAbsorbed(EigruliaAbsorb Power) const;

	/** Сервер: перша перемога над такою елітою відкриває її силу */
	void Absorb(EigruliaAbsorb Power);

	/** Сервер: що гравець приніс зі свого профілю */
	void SetAbsorbed(uint8 Bits) { Absorbed = Bits; }
	uint8 GetAbsorbed() const { return Absorbed; }

	/** Напис про нову силу, порожній = нічого */
	FString GetNotice() const;

	// ----- Підсумкові множники -----

	/** Рівень, відлуння і стан героя (прокляття, голод) */
	float GetDamageScale() const;

	/** Сила афікса на атаках. 0 = немає */
	float GetAffixPower(EigruliaAffix Affix) const;
	float GetSkillScale() const;
	float GetResourceScale() const;

	/** Сервер: ворог загинув від цього гравця */
	void HandleKill();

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

	/** Прийшов з попередньої карти: HP і ресурс звідти */
	bool bTravelled = false;
	float TravelHealth = 0.f;
	float TravelResource = 0.f;
	float BaseMaxHealth = 100.f;
	float BaseMaxStamina = 100.f;

	UPROPERTY(ReplicatedUsing = OnRep_Hero)
	EigruliaHero Hero = EigruliaHero::None;

	UFUNCTION()
	void OnRep_Hero();

	UPROPERTY(Replicated)
	int32 Level = 1;

	UPROPERTY(Replicated)
	int32 Xp = 0;

	/** Витрачати їх поки ніде: дерево навичок ще не спроєктоване */
	UPROPERTY(Replicated)
	int32 SkillPoints = 0;

	UPROPERTY(Replicated)
	TArray<EigruliaEcho> Echoes;

	UPROPERTY(Replicated)
	uint8 Absorbed = 0;

	FString Notice;
	double NoticeEnds = -1.0;

	UFUNCTION(Client, Reliable)
	void Client_Absorbed(EigruliaAbsorb Power, uint8 Bits);

	/** Три варіанти, які бачить тільки власник */
	UPROPERTY(Replicated)
	TArray<EigruliaEcho> Offer;

	/** Сервер: ще не показані вибори */
	TArray<EigruliaAffix> OfferQueue;

	void MakeOffer();
	void RefreshStats();

	/** Сервер: передає зміну HP поточному тілу гравця */
	void OnHealthChanged(const FOnAttributeChangeData& Data);
};
