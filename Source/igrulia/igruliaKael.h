// Каэль: комбо косою й кулаками, кидок коси, блок, перевантаження, шкала прокляття і голод коси

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "igruliaGA_BasicAttack.h"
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

	/** Сервер. Герой змінився: видати або прибрати косу */
	void Refresh();

protected:
	/** Серія ударів косою. Новий рух = новий рядок, код не змінюється */
	UPROPERTY(EditDefaultsOnly, Category = "Kael")
	TArray<FigruliaAttackMove> ScytheMoves;

	/** Без коси: слабкі швидкі удари, зате більше енергії */
	UPROPERTY(EditDefaultsOnly, Category = "Kael")
	TArray<FigruliaAttackMove> FistMoves;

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
};
