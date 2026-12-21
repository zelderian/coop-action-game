// Плита тестового полігону: наступив, і сервер виконує дію (хвиля ворогів, очищення, лікування)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "igruliaTestPad.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class UigruliaEnemyData;

UENUM(BlueprintType)
enum class EigruliaPadAction : uint8
{
	SpawnEnemies,
	ClearEnemies,
	HealTeam,
	BecomeKael,
	BecomeNaomi,
	/** Рівень і вибір відлуння, щоб перевірити їх без бою */
	GiveReward,
	/** Уся команда починає забіг з двору фортеці */
	StartRun,
	/** Одразу в тронний зал, щоб перевірити стража й боса */
	GoToBoss,
	/** Відкрити всі поглинуті сили тому, хто став */
	LearnPowers
};

UCLASS()
class AigruliaTestPad : public AActor
{
	GENERATED_BODY()

public:
	AigruliaTestPad();

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UBoxComponent> Trigger;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UTextRenderComponent> Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pad")
	EigruliaPadAction Action = EigruliaPadAction::SpawnEnemies;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pad")
	FString LabelText = TEXT("PAD");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pad", meta = (ClampMin = "1", ClampMax = "20"))
	int32 EnemyCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pad")
	TObjectPtr<UigruliaEnemyData> EnemyData;

	/** Загін з різних ворогів. Якщо не порожній, EnemyCount і EnemyData не використовуються */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pad")
	TArray<TObjectPtr<UigruliaEnemyData>> Squad;

	/** Де з'являються вороги (координати рівня) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pad")
	FVector SpawnLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pad")
	float SpawnYaw = 0.f;

	/** Захист від повторного спрацювання (с) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pad")
	float Cooldown = 2.f;

	double LastUseTime = -100.0;

	UFUNCTION()
	void OnTriggerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
