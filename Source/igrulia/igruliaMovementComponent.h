// Паркур: підтягування на край, біг по стіні, стрибок від стіни.
// Усе рахується всередині компонента руху, тому гравець-клієнт не відчуває затримки, а сервер перевіряє той самий рух

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "igruliaMovementComponent.generated.h"

/** Підрежими MOVE_Custom */
namespace igruliaMove
{
	constexpr uint8 Mantle = 1;
	constexpr uint8 WallRun = 2;
}

UCLASS()
class UigruliaMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	/** Чи вміє цей герой паркур (Каэль так) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Parkour")
	bool bParkour = true;

	/** Як високо над ступнями дістають руки (см) */
	UPROPERTY(EditDefaultsOnly, Category = "Parkour")
	float MantleReach = 220.f;

	UPROPERTY(EditDefaultsOnly, Category = "Parkour")
	float MantleSpeed = 550.f;

	UPROPERTY(EditDefaultsOnly, Category = "Parkour")
	float WallRunSpeed = 620.f;

	/** Частка гравітації під час бігу по стіні: менше = довше */
	UPROPERTY(EditDefaultsOnly, Category = "Parkour")
	float WallRunGravity = 0.3f;

	/** Стрибок від стіни: від неї і вгору */
	UPROPERTY(EditDefaultsOnly, Category = "Parkour")
	float WallJumpAway = 450.f;

	UPROPERTY(EditDefaultsOnly, Category = "Parkour")
	float WallJumpUp = 540.f;

	bool IsMantling() const { return MovementMode == MOVE_Custom && CustomMovementMode == igruliaMove::Mantle; }
	bool IsWallRunning() const { return MovementMode == MOVE_Custom && CustomMovementMode == igruliaMove::WallRun; }
	bool CanWallJump() const;

	// ----- Ухилення: короткий ривок по землі. Передається на сервер разом з рухом -----

	void RequestDodge() { bWantsDodge = true; }

	/** Ривок щойно був: удар стає ударом з ривка */
	bool JustDodged() const;
	bool IsDodging() const { return DodgeLeft > 0.f; }

	virtual float GetMaxSpeed() const override;
	virtual float GetGravityZ() const override;
	virtual FRotator ComputeOrientToMovementRotation(const FRotator& CurrentRotation, float DeltaTime, FRotator& DeltaRotation) const override;
	virtual float GetMaxAcceleration() const override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void UpdateCharacterStateAfterMovement(float DeltaSeconds) override;

	// Доступні збереженим рухам (FigruliaSavedMove)
	bool bWantsDodge = false;
	bool bAttacking = false;
	bool bCasting = false;

	/** Каэль падає з косою вниз. Кінчається на землі */
	bool bPlunging = false;
	float DodgeLeft = 0.f;
	float DodgeCooldownLeft = 0.f;
	FVector DodgeDirection = FVector::ForwardVector;

	virtual float GetMaxBrakingDeceleration() const override;
	virtual FVector GetAirControl(float DeltaTime, float TickAirControl, const FVector& FallAcceleration) override;

	virtual bool CanAttemptJump() const override;
	virtual bool DoJump(bool bReplayingMoves, float DeltaTime) override;

protected:
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;

private:
	void TryDodge();
	double LastDodgeTime = -10.0;

	/** Ривок у повітрі один до приземлення */
	bool bAirDodgeUsed = false;

	FVector MantleTarget = FVector::ZeroVector;
	bool bMantleTargetValid = false;

	FVector WallNormal = FVector::ZeroVector;

	/** Від цієї стіни вже відштовхувалися. Скидається на землі: по одній стіні нескінченно не залізеш */
	FVector LastWallNormal = FVector::ZeroVector;

	bool CanParkour() const;
	bool IsUsedWall(const FVector& Normal) const;
	bool TraceWall(const FVector& Direction, float Distance, FHitResult& OutHit, float HeightOffset = 0.f) const;
	bool FindWallForJump(FVector& OutNormal) const;
	bool TryMantle();
	bool TryWallRun();
	void PhysMantle(float DeltaTime);
	void PhysWallRun(float DeltaTime);
};

/** Рух ворога: у стрибку навігація не підрулює, інакше він недолітає до краю */
UCLASS()
class UigruliaEnemyMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	virtual void RequestDirectMove(const FVector& MoveVelocity, bool bForceMaxSpeed) override
	{
		if (!IsFalling())
		{
			Super::RequestDirectMove(MoveVelocity, bForceMaxSpeed);
		}
	}

	virtual float GetMaxSpeed() const override;

	virtual void RequestPathMove(const FVector& MoveInput) override
	{
		if (!IsFalling())
		{
			Super::RequestPathMove(MoveInput);
		}
	}
};
