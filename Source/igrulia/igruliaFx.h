// Короткий спалах: куля, стовп або промінь. Заглушка для ефектів, поки немає Niagara. Видно всім гравцям

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "igruliaFx.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UENUM()
enum class EigruliaFxShape : uint8
{
	Sphere,
	Column,
	Beam,
	Ring	// плаский круг на підлозі
};

USTRUCT()
struct FigruliaFxData
{
	GENERATED_BODY()

	UPROPERTY()
	EigruliaFxShape Shape = EigruliaFxShape::Sphere;
	UPROPERTY()
	FLinearColor Color = FLinearColor::White;
	/** Радіус (см). Для променя товщина */
	UPROPERTY()
	float Size = 100.f;
	UPROPERTY()
	float Life = 0.35f;
	/** Початок і кінець променя */
	UPROPERTY()
	FVector Start = FVector::ZeroVector;
	UPROPERTY()
	FVector End = FVector::ZeroVector;
	/** Не розширюється і не гасне до кінця (телеграф, зона) */
	UPROPERTY()
	bool bSteady = false;
};

UCLASS()
class AigruliaFx : public AActor
{
	GENERATED_BODY()

public:
	AigruliaFx();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Сервер */
	static AigruliaFx* Spawn(UWorld* World, const FVector& Location, const FigruliaFxData& Data);
	static void Burst(UWorld* World, const FVector& Location, float Radius, const FLinearColor& Color, float Life = 0.35f);
	static void Beam(UWorld* World, const FVector& From, const FVector& To, const FLinearColor& Color, float Width = 12.f, float Life = 0.25f);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Material;

	UPROPERTY(Replicated)
	FigruliaFxData Data;

	float Age = 0.f;
};
