#include "igruliaMovementComponent.h"
#include "igruliaCharacter.h"
#include "igruliaBalance.h"
#include "igruliaEnemy.h"
#include "igruliaKael.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

bool UigruliaMovementComponent::CanParkour() const
{
	const AigruliaCharacter* Hero = Cast<AigruliaCharacter>(CharacterOwner);
	return bParkour && Hero && Hero->IsAlive() && Hero->GetHero() != EigruliaHero::Naomi && UpdatedComponent; // Наомі не паркурить
}

bool UigruliaMovementComponent::IsUsedWall(const FVector& Normal) const
{
	// Під час повторного програвання рухів після корекції історію стін не перевіряємо
	return !CharacterOwner->bClientUpdating && FVector::DotProduct(Normal, LastWallNormal) > 0.9f;
}

bool UigruliaMovementComponent::TraceWall(const FVector& Direction, float Distance, FHitResult& OutHit, float HeightOffset) const
{
	const FVector Start = UpdatedComponent->GetComponentLocation() + FVector(0.f, 0.f, HeightOffset);
	const float Radius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ParkourWall), false, CharacterOwner);
	return GetWorld()->LineTraceSingleByObjectType(OutHit, Start, Start + Direction * (Radius + Distance),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params)
		&& FMath::Abs(OutHit.ImpactNormal.Z) < 0.25f;
}

bool UigruliaMovementComponent::FindWallForJump(FVector& OutNormal) const
{
	float Best = TNumericLimits<float>::Max();
	for (int32 i = 0; i < 8; ++i)
	{
		FHitResult Hit;
		if (TraceWall(FRotator(0.f, i * 45.f, 0.f).Vector(), 40.f, Hit) && Hit.Distance < Best)
		{
			Best = Hit.Distance;
			OutNormal = Hit.ImpactNormal.GetSafeNormal2D();
		}
	}
	return Best < TNumericLimits<float>::Max();
}

bool UigruliaMovementComponent::CanWallJump() const
{
	if (!CanParkour())
	{
		return false;
	}
	if (IsWallRunning())
	{
		return true;
	}
	FVector Normal;
	return IsFalling() && FindWallForJump(Normal) && !IsUsedWall(Normal);
}

float UigruliaMovementComponent::GetMaxBrakingDeceleration() const
{
	// Заклинання в стрибку не зупиняє політ: інерція лишається
	if (IsFalling() && bCasting)
	{
		return 0.f;
	}
	// Каэль у повітрі легкий: розгін від ривка, стіни чи кроку крізь портал не гасне
	const AigruliaCharacter* Hero = Cast<AigruliaCharacter>(CharacterOwner);
	if (IsFalling() && Hero && Hero->GetHero() == EigruliaHero::Kael)
	{
		return 150.f;
	}
	// Після стрибка від стіни політ не гальмується, інакше до сусідньої стіни не долетіти
	return IsFalling() && !LastWallNormal.IsZero() ? 100.f : Super::GetMaxBrakingDeceleration();
}

FVector UigruliaMovementComponent::GetAirControl(float DeltaTime, float TickAirControl, const FVector& FallAcceleration)
{
	// Тиснути назад у ту саму стіну майже не допомагає
	const bool bBackToWall = !LastWallNormal.IsZero() && FVector::DotProduct(FallAcceleration.GetSafeNormal2D(), LastWallNormal) < -0.3f;
	return Super::GetAirControl(DeltaTime, bBackToWall ? TickAirControl * 0.2f : TickAirControl, FallAcceleration);
}

bool UigruliaMovementComponent::CanAttemptJump() const
{
	return Super::CanAttemptJump() || IsWallRunning();
}

bool UigruliaMovementComponent::DoJump(bool bReplayingMoves, float DeltaTime)
{
	if (!CanWallJump())
	{
		return Super::DoJump(bReplayingMoves, DeltaTime);
	}

	FVector Normal = WallNormal;
	if (!IsWallRunning())
	{
		FindWallForJump(Normal);
	}
	LastWallNormal = Normal;

	const FVector Along = FVector::VectorPlaneProject(FVector(Velocity.X, Velocity.Y, 0.f), Normal);
	Velocity = Along * 0.8f + Normal * WallJumpAway + FVector(0.f, 0.f, WallJumpUp);
	SetMovementMode(MOVE_Falling);

	// Після стіни подвійний стрибок знову доступний (рушій сам додасть одиницю)
	CharacterOwner->JumpCurrentCount = 0;
	return true;
}

void UigruliaMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	DodgeCooldownLeft = FMath::Max(DodgeCooldownLeft - DeltaSeconds, 0.f);
	if (bWantsDodge)
	{
		TryDodge();
	}
	if (bPlunging)
	{
		if (IsFalling())
		{
			const FVector Steer = Acceleration.GetSafeNormal2D() * 250.f;
			Velocity = FVector(Steer.X, Steer.Y, -UigruliaBalance::Get().PlungeSpeed);
			return; // жодних стін і країв
		}
		bPlunging = false;
	}

	// Паркур починається тільки в повітрі й тільки коли гравець тисне рух
	if (IsFalling() && CanParkour() && !Acceleration.IsNearlyZero() && !TryMantle())
	{
		TryWallRun();
	}
}

bool UigruliaMovementComponent::TryMantle()
{
	if (Velocity.Z > 350.f)
	{
		return false;
	}

	const FVector Forward = Acceleration.GetSafeNormal2D();
	const FVector Location = UpdatedComponent->GetComponentLocation();
	const float HalfHeight = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Radius = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float Feet = Location.Z - HalfHeight;

	FHitResult Wall;
	if (!TraceWall(Forward, 35.f, Wall) && !TraceWall(Forward, 35.f, Wall, HalfHeight * 0.8f) && !TraceWall(Forward, 35.f, Wall, -HalfHeight * 0.6f))
	{
		return false;
	}
	const FVector Into = -Wall.ImpactNormal.GetSafeNormal2D();
	if (FVector::DotProduct(Into, Forward) < 0.6f)
	{
		return false;
	}

	// Шукаємо верх краю: від висоти рук вниз
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ParkourLedge), false, CharacterOwner);
	const FCollisionObjectQueryParams Static(ECC_WorldStatic);
	const FVector Over = Wall.ImpactPoint + Into * 30.f;
	FHitResult Top;
	if (!GetWorld()->LineTraceSingleByObjectType(Top, FVector(Over.X, Over.Y, Feet + MantleReach), FVector(Over.X, Over.Y, Feet + 45.f), Static, Params)
		|| Top.bStartPenetrating || !IsWalkable(Top))
	{
		return false;
	}

	// Чи вміститься тіло нагорі і чи вільно над головою
	const FVector Target = FVector(Wall.ImpactPoint.X, Wall.ImpactPoint.Y, Top.ImpactPoint.Z + HalfHeight + 3.f) + Into * (Radius * 0.8f);
	const FCollisionShape Body = FCollisionShape::MakeCapsule(Radius * 0.9f, HalfHeight * 0.97f);
	if (GetWorld()->OverlapAnyTestByObjectType(Target, FQuat::Identity, Static, Body, Params)
		|| GetWorld()->SweepTestByObjectType(Location, FVector(Location.X, Location.Y, Target.Z), FQuat::Identity, Static,
			FCollisionShape::MakeCapsule(Radius * 0.7f, HalfHeight * 0.9f), Params))
	{
		return false;
	}

	MantleTarget = Target;
	bMantleTargetValid = true;
	SetMovementMode(MOVE_Custom, igruliaMove::Mantle);
	return true;
}

void UigruliaMovementComponent::PhysMantle(float DeltaTime)
{
	const FVector Start = UpdatedComponent->GetComponentLocation();
	if (!bMantleTargetValid || FVector::DistSquared(Start, MantleTarget) > FMath::Square(500.f))
	{
		SetMovementMode(MOVE_Falling);
		return;
	}

	// Спершу вгору, потім уперед
	FVector Goal = MantleTarget;
	if (Start.Z < MantleTarget.Z - 1.f)
	{
		Goal.X = Start.X;
		Goal.Y = Start.Y;
	}
	const FVector Delta = (Goal - Start).GetClampedToMaxSize(MantleSpeed * DeltaTime);
	FHitResult Hit;
	SafeMoveUpdatedComponent(Delta, UpdatedComponent->GetComponentQuat(), true, Hit);

	const FVector Moved = UpdatedComponent->GetComponentLocation() - Start;
	Velocity = Moved / DeltaTime;

	if (FVector::DistSquared(UpdatedComponent->GetComponentLocation(), MantleTarget) < 9.f)
	{
		bMantleTargetValid = false;
		Velocity = (Velocity * FVector(1.f, 1.f, 0.f)).GetClampedToMaxSize(300.f);
		SetMovementMode(MOVE_Walking);
	}
	else if (Moved.SizeSquared() < 0.01f)
	{
		// Застряг (наприклад, край зайняв ворог): відпускаємо
		bMantleTargetValid = false;
		SetMovementMode(MOVE_Falling);
	}
}

bool UigruliaMovementComponent::TryWallRun()
{
	const FVector Flat(Velocity.X, Velocity.Y, 0.f);
	if (Flat.SizeSquared() < FMath::Square(350.f) || Velocity.Z < -450.f || Velocity.Z > 300.f)
	{
		return false;
	}

	const FVector Heading = Acceleration.GetSafeNormal2D();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Flat.GetSafeNormal());
	FHitResult Wall;
	if (!TraceWall(Side, 30.f, Wall) && !TraceWall(-Side, 30.f, Wall))
	{
		return false;
	}
	const FVector Normal = Wall.ImpactNormal.GetSafeNormal2D();

	// Тиснути треба вздовж стіни, а не в неї, і бути достатньо високо над землею
	if (IsUsedWall(Normal) || FMath::Abs(FVector::DotProduct(Heading, Normal)) > 0.6f)
	{
		return false;
	}
	const FVector Location = UpdatedComponent->GetComponentLocation();
	const float HalfHeight = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ParkourFloor), false, CharacterOwner);
	if (GetWorld()->LineTraceTestByObjectType(Location, Location - FVector(0.f, 0.f, HalfHeight + 70.f),
		FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return false;
	}

	WallNormal = Normal;
	LastWallNormal = Normal;
	Velocity.Z = FMath::Clamp(Velocity.Z, 80.f, 200.f);
	SetMovementMode(MOVE_Custom, igruliaMove::WallRun);
	return true;
}

void UigruliaMovementComponent::PhysWallRun(float DeltaTime)
{
	const FVector Along = FVector::VectorPlaneProject(FVector(Velocity.X, Velocity.Y, 0.f), WallNormal).GetSafeNormal();
	FHitResult Wall;
	if (!CanParkour() || Along.IsNearlyZero() || Velocity.Z < -230.f
		|| FVector::DotProduct(Acceleration.GetSafeNormal2D(), Along) < 0.3f
		|| !TraceWall(-WallNormal, 45.f, Wall))
	{
		SetMovementMode(MOVE_Falling);
		return;
	}
	WallNormal = Wall.ImpactNormal.GetSafeNormal2D();

	const float VerticalSpeed = Velocity.Z + GetGravityZ() * WallRunGravity * DeltaTime;
	Velocity = Along * WallRunSpeed + FVector(0.f, 0.f, VerticalSpeed);

	FHitResult Hit;
	SafeMoveUpdatedComponent(Velocity * DeltaTime, UpdatedComponent->GetComponentQuat(), true, Hit);
	if (Hit.IsValidBlockingHit())
	{
		// Вперлися в перешкоду або торкнулися підлоги
		SetMovementMode(MOVE_Falling);
	}
}

void UigruliaMovementComponent::PhysCustom(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME)
	{
		return;
	}
	if (CustomMovementMode == igruliaMove::Mantle)
	{
		PhysMantle(DeltaTime);
	}
	else if (CustomMovementMode == igruliaMove::WallRun)
	{
		PhysWallRun(DeltaTime);
	}
	else
	{
		Super::PhysCustom(DeltaTime, Iterations);
	}
}

void UigruliaMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);
	if (DodgeLeft > 0.f && !IsMovingOnGround())
	{
		// Ривок з краю не перетворюється на далекий політ
		DodgeLeft = 0.f;
		Velocity = Velocity.GetClampedToMaxSize2D(MaxWalkSpeed);
	}
	if (IsMovingOnGround() || IsMantling() || IsWallRunning())
	{
		bAirDodgeUsed = false;
	}
	if (IsMovingOnGround() || IsMantling())
	{
		LastWallNormal = FVector::ZeroVector;
	}
}

// ----- Ухилення -----

namespace
{
	class FigruliaSavedMove : public FSavedMove_Character
	{
		using Super = FSavedMove_Character;

	public:
		bool bDodge = false;
		bool bAttack = false;
		bool bCast = false;
		bool bPlunge = false;
		float DodgeLeft = 0.f;
		float DodgeCooldownLeft = 0.f;
		FVector DodgeDirection = FVector::ForwardVector;

		virtual void Clear() override
		{
			Super::Clear();
			bDodge = false;
			bAttack = false;
			bCast = false;
			bPlunge = false;
			DodgeLeft = 0.f;
			DodgeCooldownLeft = 0.f;
		}

		virtual uint8 GetCompressedFlags() const override
		{
			return Super::GetCompressedFlags() | (bDodge ? FLAG_Custom_0 : 0) | (bAttack ? FLAG_Custom_1 : 0) | (bCast ? FLAG_Custom_2 : 0) | (bPlunge ? FLAG_Custom_3 : 0);
		}

		virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* Character, float MaxDelta) const override
		{
			const FigruliaSavedMove* Other = static_cast<const FigruliaSavedMove*>(NewMove.Get());
			return bDodge == Other->bDodge && bAttack == Other->bAttack && bCast == Other->bCast && bPlunge == Other->bPlunge && (DodgeLeft > 0.f) == (Other->DodgeLeft > 0.f) && Super::CanCombineWith(NewMove, Character, MaxDelta);
		}

		virtual bool IsImportantMove(const FSavedMovePtr& LastAckedMove) const override
		{
			return bDodge || Super::IsImportantMove(LastAckedMove);
		}

		virtual void SetMoveFor(ACharacter* Character, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override
		{
			Super::SetMoveFor(Character, InDeltaTime, NewAccel, ClientData);
			const UigruliaMovementComponent* Move = CastChecked<UigruliaMovementComponent>(Character->GetCharacterMovement());
			bDodge = Move->bWantsDodge;
			bAttack = Move->bAttacking;
			bCast = Move->bCasting;
			bPlunge = Move->bPlunging;
			DodgeLeft = Move->DodgeLeft;
			DodgeCooldownLeft = Move->DodgeCooldownLeft;
			DodgeDirection = Move->DodgeDirection;
		}

		virtual void PrepMoveFor(ACharacter* Character) override
		{
			Super::PrepMoveFor(Character);
			UigruliaMovementComponent* Move = CastChecked<UigruliaMovementComponent>(Character->GetCharacterMovement());
			Move->bAttacking = bAttack;
			Move->bCasting = bCast;
			Move->bPlunging = bPlunge;
			Move->DodgeLeft = DodgeLeft;
			Move->DodgeCooldownLeft = DodgeCooldownLeft;
			Move->DodgeDirection = DodgeDirection;
		}
	};

	class FigruliaPredictionData : public FNetworkPredictionData_Client_Character
	{
	public:
		explicit FigruliaPredictionData(const UCharacterMovementComponent& Movement) : FNetworkPredictionData_Client_Character(Movement) {}
		virtual FSavedMovePtr AllocateNewMove() override { return FSavedMovePtr(new FigruliaSavedMove()); }
	};
}

FNetworkPredictionData_Client* UigruliaMovementComponent::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		const_cast<UigruliaMovementComponent*>(this)->ClientPredictionData = new FigruliaPredictionData(*this);
	}
	return ClientPredictionData;
}

void UigruliaMovementComponent::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsDodge = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bAttacking = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
	bCasting = (Flags & FSavedMove_Character::FLAG_Custom_2) != 0;
	const AigruliaCharacter* Hero = Cast<AigruliaCharacter>(CharacterOwner);
	bPlunging = (Flags & FSavedMove_Character::FLAG_Custom_3) != 0 && Hero && Hero->CanAct() && Hero->GetKael()->HasScythe();
}

void UigruliaMovementComponent::TryDodge()
{
	bWantsDodge = false;
	AigruliaCharacter* Hero = Cast<AigruliaCharacter>(CharacterOwner);
	if (!Hero || DodgeLeft > 0.f || DodgeCooldownLeft > 0.f || bPlunging || !Hero->CanAct())
	{
		return;
	}
	// У повітрі ривок має тільки Каэль, один до приземлення
	const bool bAir = !IsMovingOnGround();
	if (bAir && ((!IsFalling() && !IsWallRunning()) || !CanParkour() || (bAirDodgeUsed && !CharacterOwner->bClientUpdating)))
	{
		return;
	}
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	// Програвання старих рухів після корекції: витривалість уже списана, вдруге не перевіряємо
	if (!CharacterOwner->bClientUpdating && Hero->GetStamina() < Balance.DodgeCost)
	{
		return;
	}
	DodgeDirection = Acceleration.IsNearlyZero() ? CharacterOwner->GetActorForwardVector() : Acceleration.GetSafeNormal2D();
	if (bAir)
	{
		SetMovementMode(MOVE_Falling);
		bAirDodgeUsed = true;
		Velocity.Z = 0.f;
	}
	DodgeLeft = Balance.DodgeTime;
	DodgeCooldownLeft = Balance.DodgeTime + (Hero->GetHero() == EigruliaHero::Kael ? Balance.KaelDodgeCooldown : Balance.DodgeCooldown);
	LastDodgeTime = GetWorld()->GetTimeSeconds();
	if (CharacterOwner->HasAuthority())
	{
		Hero->HandleDodge();
	}
	if (!CharacterOwner->bClientUpdating && CharacterOwner->IsLocallyControlled())
	{
		Hero->InterruptAttack(); // ухилення перериває удар
	}
}

void UigruliaMovementComponent::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	if (DodgeLeft > 0.f)
	{
		Velocity = DodgeDirection * UigruliaBalance::Get().DodgeSpeed;
		return;
	}
	Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
}

void UigruliaMovementComponent::UpdateCharacterStateAfterMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateAfterMovement(DeltaSeconds);
	if (DodgeLeft > 0.f)
	{
		DodgeLeft -= DeltaSeconds;
		if (DodgeLeft <= 0.f)
		{
			Velocity = Velocity.GetClampedToMaxSize2D(MaxWalkSpeed);
		}
	}
}

float UigruliaMovementComponent::GetMaxSpeed() const
{
	const AigruliaCharacter* Hero = Cast<AigruliaCharacter>(CharacterOwner);
	const float Speed = Super::GetMaxSpeed();
	if (!Hero)
	{
		return Speed;
	}
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	const bool bKael = Hero->GetHero() == EigruliaHero::Kael && Hero->IsAlive();
	const float Base = Speed * (bKael ? Balance.KaelSpeed : 1.f) * (Hero->IsCarrying() ? Balance.CarrySpeed : 1.f);
	return IsMovingOnGround() ? Base * Hero->GetSpeedScale() * (!bAttacking ? 1.f : bKael ? Balance.KaelAttackSpeed : Balance.AttackSpeed) : Base;
}

float UigruliaMovementComponent::GetGravityZ() const
{
	const float Gravity = Super::GetGravityZ();
	if (!IsFalling() || bPlunging)
	{
		return Gravity;
	}
	if (DodgeLeft > 0.f)
	{
		return 0.f; // ривок у повітрі йде рівно
	}
	// Удари в повітрі трохи тримають Каэля над землею
	const AigruliaCharacter* Hero = Cast<AigruliaCharacter>(CharacterOwner);
	return bAttacking && Velocity.Z < 0.f && Hero && Hero->GetHero() == EigruliaHero::Kael ? Gravity * UigruliaBalance::Get().AirAttackGravity : Gravity;
}

bool UigruliaMovementComponent::JustDodged() const
{
	return DodgeLeft > 0.f || GetWorld()->GetTimeSeconds() - LastDodgeTime < UigruliaBalance::Get().DodgeTime + 0.15f;
}

FRotator UigruliaMovementComponent::ComputeOrientToMovementRotation(const FRotator& CurrentRotation, float DeltaTime, FRotator& DeltaRotation) const
{
	// Удар і блок завжди туди, куди дивиться камера, навіть коли герой відступає
	const AigruliaCharacter* Hero = Cast<AigruliaCharacter>(CharacterOwner);
	if (Hero && Hero->GetController() && (bAttacking || Hero->GetKael()->IsBlocking()))
	{
		return FRotator(0.f, Hero->GetControlRotation().Yaw, 0.f);
	}
	return Super::ComputeOrientToMovementRotation(CurrentRotation, DeltaTime, DeltaRotation);
}

float UigruliaMovementComponent::GetMaxAcceleration() const
{
	// Біля межі прокляття тіло слухається гірше: довше розганяється і повертає
	const AigruliaCharacter* Hero = Cast<AigruliaCharacter>(CharacterOwner);
	return Super::GetMaxAcceleration() * (Hero && Hero->GetKael() ? Hero->GetKael()->GetControlScale() : 1.f);
}

float UigruliaEnemyMovementComponent::GetMaxSpeed() const
{
	const AigruliaEnemy* Enemy = Cast<AigruliaEnemy>(CharacterOwner);
	return Super::GetMaxSpeed() * (Enemy && Enemy->GetStatus() ? Enemy->GetStatus()->GetSpeedScale() : 1.f);
}
