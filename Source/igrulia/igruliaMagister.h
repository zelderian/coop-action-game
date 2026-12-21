// Магістр ордену, бос «Пустих лат». Три фази на одній смузі HP:
// лицар (чесний бій на мечах), збирач (одягає старі лати з куп), темрява (світло гасне, ранити можна лише у світлі лампади)

#pragma once

#include "CoreMinimal.h"
#include "igruliaEnemy.h"
#include "igruliaEnemyData.h"
#include "igruliaMagister.generated.h"

class AigruliaArmorPile;

UENUM()
enum class EigruliaMagisterStage : uint8
{
	Knight,
	Collector,
	Darkness
};

UCLASS()
class AigruliaMagister : public AigruliaEnemy
{
	GENERATED_BODY()

public:
	AigruliaMagister(const FObjectInitializer& ObjectInitializer);

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float GetIncomingDamageScale(const FGameplayTagContainer& Types, const UAbilitySystemComponent* Attacker) override;
	virtual void HandleParried() override;

	EigruliaMagisterStage GetStage() const { return Stage; }
	int32 GetPlates() const { return Plates; }

	/** Темрява: зараз його можна поранити */
	bool IsExposed() const;

	/** Репліка на екрані, порожня = мовчить */
	FString GetLine() const;

	// Частки HP, на яких міняється фаза
	static constexpr float CollectorHealth = 0.66f;
	static constexpr float DarknessHealth = 0.33f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void UpdateVisuals() override;
	virtual FLinearColor GetRestColor() const override;
	virtual void OnHealthChanged(const FOnAttributeChangeData& Data) override;
	virtual void EndSpecial() override;
	virtual bool IsAttackAllowed(const FigruliaEnemyAttack& Attack) const override;
	virtual void Die() override;

	/** Надбавка HP за кожного гравця після першого */
	UPROPERTY(EditDefaultsOnly, Category = "Magister")
	float HealthPerPlayer = 0.6f;

	/** Частка шкоди, яка проходить крізь зібрані лати */
	UPROPERTY(EditDefaultsOnly, Category = "Magister")
	float PlatedDamage = 0.35f;

	/** Скільки шкоди збиває одну пластину (для одного гравця) */
	UPROPERTY(EditDefaultsOnly, Category = "Magister")
	float PlateHealth = 45.f;

	UPROPERTY(EditDefaultsOnly, Category = "Magister")
	int32 PlatesPerPile = 3;

	/** Скільки секунд тягне лати з куп: за цей час купи можна розбити */
	UPROPERTY(EditDefaultsOnly, Category = "Magister")
	float PullTime = 3.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Magister")
	float PullCooldown = 10.f;

	/** Скільки витримує світло, перш ніж відкинути лампаду (с) */
	UPROPERTY(EditDefaultsOnly, Category = "Magister")
	float LightPatience = 7.f;

	UPROPERTY(EditDefaultsOnly, Category = "Magister")
	float GustRadius = 500.f;

	UPROPERTY(ReplicatedUsing = OnRep_Stage)
	EigruliaMagisterStage Stage = EigruliaMagisterStage::Knight;

	UPROPERTY(ReplicatedUsing = OnRep_Stage)
	int32 Plates = 0;

	UFUNCTION()
	void OnRep_Stage();

	/** Зібрані уламки лат на тілі */
	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TArray<TObjectPtr<UStaticMeshComponent>> PlateMeshes;

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_Say(const FString& Text);

	FString Line;
	double LineEnds = -1.0;
	bool bHallDark = false;

	/** Погасити або запалити світло залу (усе з тегом HallLight) */
	void SetHallDark(bool bDark);

	// ----- Сервер -----

	enum class EAct : uint8
	{
		None,
		Pull,	// тягне лати з куп
		Fall,	// обладунок розпався, темрява виходить
		Gust	// порив, який відкидає лампаду
	};

	EAct Act = EAct::None;
	bool bEngaged = false;
	bool bMarkSeen = false;
	int32 PlayerCount = 1;
	int32 Parries = 0;
	float PlateDamage = 0.f;
	float PullTimer = 0.f;
	float LitTime = 0.f;
	TArray<TWeakObjectPtr<AigruliaArmorPile>> Pulled;

	/** Бій почався: HP під кількість гравців */
	void Engage();
	void Begin(EAct NewAct, float Duration);
	void BeginPull();
	void EnterStage(EigruliaMagisterStage NewStage);
	void BlowLanternAway();
};
