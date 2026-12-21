// Наомі: заклинання комбінаціями рун. Утримує Ctrl, вводить руни напрямками руху,
// правильна комбінація дає заряджену сферу, ЛКМ випускає, ПКМ скасовує.
// Введення рахується в гравця, на сервер іде тільки номер заклинання, а мана й шкода перевіряються там

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "igruliaGA_BasicAttack.h"
#include "igruliaStatus.h"
#include "igruliaNaomi.generated.h"

class AigruliaCharacter;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UENUM(BlueprintType)
enum class EigruliaSpellKind : uint8
{
	Bolt,		// снаряд з вибухом або без
	Spark,		// миттєвий розряд у найближчу ціль перед собою
	Pillar,		// вибух по площі після телеграфу
	Storm,		// зона, яка діє кілька секунд
	Chain,		// блискавка перескакує між цілями
	Wave,		// широка хвиля темряви по землі
	Veil		// ховає союзника під прицілом, а якщо його немає, то саму Наомі
};

USTRUCT(BlueprintType)
struct FigruliaSpell
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell")
	FString Name;

	/** Комбінація: U, D, L, R. Жодна не може бути початком іншої */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell")
	FString Runes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell")
	EigruliaSpellKind Kind = EigruliaSpellKind::Bolt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell")
	FGameplayTag Element;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell")
	EigruliaStatus Status = EigruliaStatus::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell")
	FLinearColor Color = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell")
	float Mana = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell")
	float Damage = 20.f;

	/** Радіус вибуху, зони або стрибка блискавки (см) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell")
	float Radius = 0.f;

	/** На яку відстань дістає (см) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell")
	float Range = 2500.f;

	/** Швидкість снаряда (см/с) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell")
	float Speed = 1800.f;

	/** Телеграф стовпа або тривалість зони (с) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell")
	float Duration = 0.f;

	/** Потрібен посох. У прототипі він є одразу */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell")
	bool bStaff = false;

	/** Сила еліти, без якої заклинання ще немає в книзі */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spell")
	EigruliaAbsorb Needs = EigruliaAbsorb::None;
};

UCLASS()
class UigruliaNaomiComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UigruliaNaomiComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	const TArray<FigruliaSpell>& GetSpells() const { return Spells; }
	const FigruliaSpell* GetCharged() const { return Spells.IsValidIndex(Charged) ? &Spells[Charged] : nullptr; }
	bool IsKnown(const FigruliaSpell& Spell) const;
	const FString& GetTyped() const { return Typed; }
	bool IsMistake() const { return MistakeLeft > 0.f; }
	bool IsEntering() const { return bEntering; }
	FigruliaAttackMove GetStaffMove() const { return StaffMove; }

	// ----- Введення (тільки в гравця) -----

	void SetEntering(bool bHeld);
	void AddRune(TCHAR Rune);

	/** Випустити заряджене заклинання. false = нічого не заряджено */
	bool Release();
	void Cancel();

	/** Герой змінився: показати або сховати посох (на всіх машинах) */
	void Refresh();

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Naomi")
	TArray<FigruliaSpell> Spells;

	/** Удар посохом, коли нічого не заряджено */
	UPROPERTY(EditDefaultsOnly, Category = "Naomi")
	FigruliaAttackMove StaffMove;

	UPROPERTY(ReplicatedUsing = OnRep_Charged)
	int32 Charged = INDEX_NONE;

	UFUNCTION()
	void OnRep_Charged();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Staff;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Orb;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> OrbMaterial;

	FString Typed;
	bool bEntering = false;
	float MistakeLeft = 0.f;
	float IdleTime = 0.f;

	AigruliaCharacter* GetHero() const;

	UFUNCTION(Server, Reliable)
	void Server_Charge(int32 Index);

	/** Сервер не прийняв заклинання (мани мало) */
	UFUNCTION(Client, Reliable)
	void Client_Rejected();

	UFUNCTION(Server, Reliable)
	void Server_Release(FVector_NetQuantize AimPoint);

	UFUNCTION(Server, Reliable)
	void Server_Cancel();

	// ----- Сервер -----

	void CastSpell(const FigruliaSpell& Spell, const FVector& AimPoint);
	void CastSpark(const FigruliaSpell& Spell, const FVector& From, const FVector& Direction, float Damage);
	void CastVeil(const FigruliaSpell& Spell, const FVector& From, const FVector& Direction);
	void CastChain(const FigruliaSpell& Spell, const FVector& From, const FVector& Direction, float Damage);
	AActor* FindTarget(const FVector& From, const FVector& Direction, float Range, float HalfAngle) const;
};
