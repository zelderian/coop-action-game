// Двір фортеці: утримати точку, поки сервер насилає хвилі. Керівник витрачає «кредити» на ворогів,
// складність росте з часом і кількістю гравців. Мета виконана = відкривається портал

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "igruliaWaveDirector.generated.h"

class UigruliaEnemyData;
class AigruliaEnemy;

/** Ворог, якого може купити керівник */
USTRUCT(BlueprintType)
struct FigruliaWaveUnit
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave")
	TObjectPtr<UigruliaEnemyData> Data;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave")
	int32 Cost = 1;

	/** З якої хвилі з'являється */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave")
	int32 FirstWave = 1;

	/** Скільки таких може бути живими одночасно */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wave")
	int32 MaxAlive = 20;
};

UENUM(BlueprintType)
enum class EigruliaYardState : uint8
{
	Waiting,	// ніхто ще не став на точку
	Holding,
	Portal,		// мета виконана, треба дійти до порталу
	Cleared
};

UCLASS()
class AigruliaWaveDirector : public AActor
{
	GENERATED_BODY()

public:
	AigruliaWaveDirector();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	EigruliaYardState GetState() const { return State; }
	float GetProgress() const { return Progress; }
	int32 GetWave() const { return Wave; }
	bool IsHeld() const { return bHeld; }
	float GetHoldRadius() const { return HoldRadius; }
	FVector GetPortalLocation() const { return PortalLocation; }

protected:
	virtual void BeginPlay() override;

	/** Скільки секунд треба простояти на точці (разом) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yard")
	float HoldTime = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yard", Replicated)
	float HoldRadius = 600.f;

	/** Найдовша пауза між хвилями (с). Якщо ворогів майже не лишилось, наступна приходить раніше */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yard")
	float WaveInterval = 22.f;

	/** Кредити першої хвилі для одного гравця */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yard")
	float BaseCredits = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yard")
	float CreditsPerWave = 1.5f;

	/** Надбавка за кожного гравця після першого */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yard")
	float CreditsPerPlayer = 0.6f;

	/** Більше ворогів одночасно не буває */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yard")
	int32 MaxAlive = 20;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yard")
	TArray<FigruliaWaveUnit> Units;

	/** Виходить один раз, коли утримано EliteProgress */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yard")
	TObjectPtr<UigruliaEnemyData> Elite;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yard")
	float EliteProgress = 0.6f;

	/** Ворота і проломи (координати рівня) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yard")
	TArray<FVector> SpawnPoints;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Yard", Replicated)
	FVector PortalLocation = FVector::ZeroVector;

	UPROPERTY(Replicated)
	EigruliaYardState State = EigruliaYardState::Waiting;

	UPROPERTY(Replicated)
	float Progress = 0.f;

	UPROPERTY(Replicated)
	int32 Wave = 0;

	/** Чи стоїть хтось на точці зараз */
	UPROPERTY(Replicated)
	bool bHeld = false;

	float WaveTimer = 0.f;
	float CheckTimer = 0.f;
	bool bEliteSent = false;

	void StartWave(int32 Players);
	void OpenPortal();
	int32 CountAlive(const UigruliaEnemyData* Data = nullptr) const;

	/** Точка подалі від гравців */
	FVector ChooseSpawnPoint() const;
	void SpawnUnit(UigruliaEnemyData* Data, const FVector& Near);
};
