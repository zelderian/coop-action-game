// Те, з чого складений бій у тронному залі: купи старих лат і ворота

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AbilitySystemInterface.h"
#include "igruliaArena.generated.h"

class UAbilitySystemComponent;
class UigruliaAttributeSet;
class UStaticMeshComponent;
struct FOnAttributeChangeData;

/** Купа старих лат. Магістр збирає з неї обладунок, гравці можуть розбити її раніше */
UCLASS()
class AigruliaArmorPile : public AActor, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AigruliaArmorPile();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	bool IsBroken() const { return bBroken || IsActorBeingDestroyed(); }

	/** Сервер: Магістр тягне лати звідси, видно промінь */
	void ShowPull(const FVector& To, float Duration);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere)
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UigruliaAttributeSet> AttributeSet;

	UPROPERTY(EditAnywhere, Category = "Pile")
	float Health = 60.f;

	bool bBroken = false;
	TWeakObjectPtr<AActor> PullBeam;

	void OnHealthChanged(const FOnAttributeChangeData& Data);
};

/** Ворота: опускаються в підлогу, коли страж загинув. Розмір задає масштаб актора */
UCLASS()
class AigruliaGate : public AActor
{
	GENERATED_BODY()

public:
	AigruliaGate();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Сервер */
	void Open() { bOpen = true; }
	bool IsOpen() const { return bOpen; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Gate")
	TObjectPtr<UStaticMeshComponent> Mesh;

protected:
	UPROPERTY(Replicated)
	bool bOpen = false;

	float Sunk = 0.f;
};
