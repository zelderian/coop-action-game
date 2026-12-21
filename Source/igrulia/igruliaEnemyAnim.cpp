#include "igruliaEnemyAnim.h"
#include "igruliaEnemy.h"
#include "igruliaCharacter.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TwoBoneIK.h"

namespace
{
	constexpr float ContactTime = 0.1f; // за скільки до кінця замаху зброя летить у ціль
	constexpr float RiseTime = 0.7f;
	constexpr float WalkAnimSpeed = 300.f;
	constexpr float JogAnimSpeed = 600.f;

	enum class EStage : uint8 { Guard, Ready, Contact, Follow, Raise, Slump };

	/** Простір персонажа (вперед, вправо, вгору) у простір моделі, повернутої на -90 */
	FVector ToMesh(const FVector& V)
	{
		return FVector(-V.Y, V.X, V.Z);
	}

	FigruliaArmPose Pose(const FVector& Hand, const FVector& Blade, float Twist = 0.f, float Lean = 0.f)
	{
		FigruliaArmPose Result;
		Result.RightHand = Hand;
		Result.RightBlade = Blade.GetSafeNormal();
		Result.Twist = Twist;
		Result.Lean = Lean;
		return Result;
	}

	FigruliaArmPose WithLeft(FigruliaArmPose Result, const FVector& Hand, float Grip = 0.f, const FVector& Blade = FVector::UpVector)
	{
		Result.LeftHand = Hand;
		Result.LeftBlade = Blade.GetSafeNormal();
		Result.LeftWeight = 1.f;
		Result.LeftGrip = Grip;
		return Result;
	}

	FigruliaArmPose SwordPose(EStage Stage, bool bSecond)
	{
		switch (Stage)
		{
		case EStage::Ready:
			return bSecond ? Pose(FVector(12, -26, 135), FVector(-0.3, -0.9, 0.35), -35)
				: Pose(FVector(-8, 38, 165), FVector(-0.75, 0.15, 0.6), 30, -6);
		case EStage::Contact:
			return bSecond ? Pose(FVector(55, 5, 118), FVector(1, 0.1, 0), 0, 10)
				: Pose(FVector(55, 8, 115), FVector(1, -0.1, 0.05), -10, 12);
		case EStage::Follow:
			return bSecond ? Pose(FVector(28, 48, 118), FVector(0.3, 0.95, 0.1), 30, 6)
				: Pose(FVector(36, -24, 82), FVector(0.5, -0.6, -0.6), -35, 14);
		case EStage::Raise:
			return Pose(FVector(12, 26, 192), FVector(0.05, 0, 1));
		case EStage::Slump:
			return Pose(FVector(30, 28, 74), FVector(0.7, 0.15, -0.6), 0, 24);
		default:
			return Pose(FVector(32, 26, 106), FVector(0.55, -0.15, 0.82), 12, 4);
		}
	}

	FigruliaArmPose DaggerPose(EStage Stage, bool bSecond)
	{
		// Руки б'ють по черзі: перший і третій удар правою, другий лівою
		const FVector RightGuard(34, 22, 112), LeftGuard(38, -18, 118);
		const FVector RightEdge(0.7, -0.4, 0.6), LeftEdge(0.7, 0.4, 0.6);
		switch (Stage)
		{
		case EStage::Ready:
			return bSecond ? WithLeft(Pose(FVector(26, 12, 108), RightEdge, -32, 4), FVector(-6, -42, 142), 1.f, FVector(-0.3, -0.5, 0.8))
				: WithLeft(Pose(FVector(-6, 42, 142), FVector(-0.3, 0.5, 0.8), 32, 4), FVector(30, -10, 112), 1.f, LeftEdge);
		case EStage::Contact:
			return bSecond ? WithLeft(Pose(FVector(12, 26, 104), RightEdge, 10, 16), FVector(58, 4, 120), 1.f, FVector(1, 0.2, 0))
				: WithLeft(Pose(FVector(58, -4, 120), FVector(1, -0.2, 0), -10, 16), FVector(12, -26, 104), 1.f, LeftEdge);
		case EStage::Follow:
			return bSecond ? WithLeft(Pose(FVector(8, 30, 104), RightEdge, 30, 18), FVector(40, 26, 96), 1.f, FVector(0.4, 0.8, -0.4))
				: WithLeft(Pose(FVector(40, -26, 96), FVector(0.4, -0.8, -0.4), -30, 18), FVector(8, -30, 104), 1.f, LeftEdge);
		case EStage::Raise:
			return WithLeft(Pose(FVector(14, 40, 168), FVector(0.3, 0.2, 0.9), 0, 10), FVector(14, -40, 168), 1.f, FVector(0.3, -0.2, 0.9));
		case EStage::Slump:
			return WithLeft(Pose(FVector(30, 26, 72), FVector(0.6, 0.2, -0.7), 0, 28), FVector(30, -26, 72), 1.f, FVector(0.6, -0.2, -0.7));
		default:
			return WithLeft(Pose(RightGuard, RightEdge, 8, 14), LeftGuard, 1.f, LeftEdge);
		}
	}

	FigruliaArmPose HalberdPose(EStage Stage, int32 Attack)
	{
		const bool bSweep = Attack == 1;
		const bool bBash = Attack == 2;
		switch (Stage)
		{
		case EStage::Ready:
			return bBash ? Pose(FVector(5, 42, 105), FVector(0.2, 0.1, 1), 25, -5)
				: bSweep ? Pose(FVector(-5, 52, 138), FVector(-0.5, 0.85, 0.25), 40)
				: Pose(FVector(-22, 40, 118), FVector(1, -0.12, 0.03), 35, -4);
		case EStage::Contact:
			return bBash ? Pose(FVector(0, 45, 100), FVector(0.1, 0.1, 1), -10, 16)
				: bSweep ? Pose(FVector(50, 18, 110), FVector(1, 0.25, -0.05), 0, 10)
				: Pose(FVector(58, 16, 124), FVector(1, -0.05, 0.02), -20, 14);
		case EStage::Follow:
			return bBash ? Pose(FVector(0, 45, 100), FVector(0.1, 0.1, 1), -10, 16)
				: bSweep ? Pose(FVector(32, -18, 102), FVector(0.3, -0.95, -0.05), -40, 10)
				: Pose(FVector(60, 16, 122), FVector(1, -0.05, 0), -20, 14);
		case EStage::Raise:
			return Pose(FVector(12, 32, 178), FVector(0, 0, 1));
		case EStage::Slump:
			return Pose(FVector(34, 30, 95), FVector(0.45, 0.2, 0.85), 0, 24);
		default:
			return Pose(FVector(20, 38, 104), FVector(0.12, 0.05, 1), 5);
		}
	}

	FigruliaArmPose BowPose(EStage Stage, float AimPitch)
	{
		switch (Stage)
		{
		case EStage::Ready:
		case EStage::Contact:
		case EStage::Follow:
		{
			// Лук піднятий у бік цілі, права рука тягне тятиву, після пострілу відлітає назад
			const FVector Chest(0, 0, 145);
			const FQuat Aim = FRotator(AimPitch, 0, 0).Quaternion();
			const FVector Draw = Stage == EStage::Follow ? FVector(-8, 34, 4) : FVector(8, 16, 2);
			return WithLeft(Pose(Chest + Aim.RotateVector(Draw), FVector::UpVector, 35),
				Chest + Aim.RotateVector(FVector(56, -6, 0)), 1.f, Aim.GetUpVector());
		}
		case EStage::Raise:
			return WithLeft(Pose(FVector(5, 30, 92), FVector::UpVector), FVector(14, -26, 185), 1.f);
		case EStage::Slump:
			return WithLeft(Pose(FVector(25, 25, 75), FVector::ForwardVector, 0, 24), FVector(28, -28, 80), 1.f, FVector(0.8, 0, 0.5));
		default:
		{
			FigruliaArmPose Guard = WithLeft(Pose(FVector(5, 30, 92), FVector::UpVector, -5), FVector(26, -30, 96), 1.f, FVector(0.55, 0.1, 0.8));
			Guard.RightWeight = 0.f;
			return Guard;
		}
		}
	}

	FigruliaArmPose StaffPose(EStage Stage, bool bRitual)
	{
		switch (Stage)
		{
		case EStage::Ready:
			return Pose(FVector(0, 40, 160), FVector(-0.4, 0.15, 0.9), 30, -6);
		case EStage::Contact:
		case EStage::Follow:
			return Pose(FVector(52, 14, 138), FVector(0.75, 0, 0.65), -18, 10);
		case EStage::Raise:
		{
			const FigruliaArmPose Raised = Pose(FVector(18, 30, 170), FVector(0.05, 0, 1));
			return bRitual ? WithLeft(Raised, FVector(52, -16, 138)) : Raised;
		}
		case EStage::Slump:
			return Pose(FVector(34, 24, 100), FVector(0.3, 0.1, 0.95), 0, 34);
		default:
			return Pose(FVector(28, 32, 108), FVector(0.12, 0, 1), 4, 5);
		}
	}

	void Approach(FigruliaArmPose& From, const FigruliaArmPose& To, float Alpha)
	{
		const auto Turn = [Alpha](const FVector& A, const FVector& B)
		{
			return FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(A, B), Alpha).RotateVector(A).GetSafeNormal();
		};
		From.RightHand = FMath::Lerp(From.RightHand, To.RightHand, Alpha);
		From.LeftHand = FMath::Lerp(From.LeftHand, To.LeftHand, Alpha);
		From.RightBlade = Turn(From.RightBlade, To.RightBlade);
		From.LeftBlade = Turn(From.LeftBlade, To.LeftBlade);
		From.RightWeight = FMath::Lerp(From.RightWeight, To.RightWeight, Alpha);
		From.LeftWeight = FMath::Lerp(From.LeftWeight, To.LeftWeight, Alpha);
		From.LeftGrip = FMath::Lerp(From.LeftGrip, To.LeftGrip, Alpha);
		From.Twist = FMath::Lerp(From.Twist, To.Twist, Alpha);
		From.Lean = FMath::Lerp(From.Lean, To.Lean, Alpha);
	}
}

FTransform UigruliaEnemyAnim::GetGripFrame(const USkeletalMeshComponent* Mesh, bool bRight)
{
	const USkeletalMesh* Asset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
	if (!Asset)
	{
		return FTransform::Identity;
	}
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	const auto Bone = [&Ref, bRight](const TCHAR* Name)
	{
		const int32 Index = Ref.FindBoneIndex(FName(FString(Name) + (bRight ? TEXT("_r") : TEXT("_l"))));
		return Index == INDEX_NONE ? FTransform::Identity : FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, Index);
	};
	const FTransform Hand = Bone(TEXT("hand"));
	const FVector IndexFinger = Hand.InverseTransformPosition(Bone(TEXT("index_01")).GetLocation());
	const FVector Pinky = Hand.InverseTransformPosition(Bone(TEXT("pinky_01")).GetLocation());
	const FVector Middle = Hand.InverseTransformPosition(Bone(TEXT("middle_01")).GetLocation());
	const FVector Grip = (IndexFinger - Pinky).GetSafeNormal();
	if (Grip.IsNearlyZero())
	{
		return FTransform::Identity; // інший скелет: зброя просто кріпиться до кістки
	}
	return FTransform(FRotationMatrix::MakeFromZX(Grip, Middle).ToQuat(), Middle * 0.95f);
}

void UigruliaEnemyAnim::BeginRise(TMap<FName, FTransform>&& FromPose)
{
	RisePose = MoveTemp(FromPose);
	RiseLeft = RiseTime;
	bHasPose = false;
}

void UigruliaEnemyAnim::Compute(float DeltaSeconds, FigruliaEnemyAnimState& Out)
{
	Out.Layers.Reset();
	const AigruliaEnemy* Enemy = Cast<AigruliaEnemy>(GetOwningActor());
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	if (!Enemy || !Mesh)
	{
		return;
	}
	const UigruliaEnemyData* Data = Enemy->GetData();
	const FigruliaMoveAnims& Moves = Data->MoveAnims;
	const auto Add = [&Out](const UAnimSequence* Sequence, float Time, float Weight)
	{
		if (Sequence && Weight > 0.01f)
		{
			Out.Layers.Add({ Sequence, FMath::Fmod(Time, FMath::Max(Sequence->GetPlayLength(), 0.01f)), Weight });
		}
	};

	// ----- Ноги: напрямок руху відносно погляду -----
	const FVector Local = Enemy->GetActorRotation().UnrotateVector(Enemy->GetVelocity());
	SmoothVelocity = FMath::Vector2DInterpTo(SmoothVelocity, FVector2D(Local.X, Local.Y), DeltaSeconds, 10.f);
	const float Speed = SmoothVelocity.Size();
	const float MoveAlpha = FMath::Clamp(Speed / 100.f, 0.f, 1.f);
	const float Jog = FMath::Clamp((Speed - 280.f) / 80.f, 0.f, 1.f);
	FallWeight = FMath::FInterpTo(FallWeight, Enemy->GetCharacterMovement()->IsFalling() ? 1.f : 0.f, DeltaSeconds, 12.f);
	IdleTime += DeltaSeconds;
	Stride = FMath::Frac(Stride + DeltaSeconds * Speed / FMath::Lerp(WalkAnimSpeed * 1.5f, JogAnimSpeed * 1.7f, Jog));

	const FVector2D Dir = SmoothVelocity.GetSafeNormal();
	const float Sum = FMath::Max(FMath::Abs(Dir.X) + FMath::Abs(Dir.Y), 0.01);
	const float Side[4] = {
		static_cast<float>(FMath::Max(Dir.X, 0.0)) / Sum, static_cast<float>(FMath::Max(-Dir.X, 0.0)) / Sum,
		static_cast<float>(FMath::Max(-Dir.Y, 0.0)) / Sum, static_cast<float>(FMath::Max(Dir.Y, 0.0)) / Sum };
	const UAnimSequence* Walks[4] = { Moves.WalkForward, Moves.WalkBack, Moves.WalkLeft, Moves.WalkRight };
	const UAnimSequence* Jogs[4] = { Moves.JogForward, Moves.JogBack, Moves.JogLeft, Moves.JogRight };
	const float Ground = 1.f - FallWeight;
	Add(Moves.Idle, IdleTime, Ground * (1.f - MoveAlpha));
	for (int32 i = 0; i < 4; ++i)
	{
		Add(Walks[i], Walks[i] ? Stride * Walks[i]->GetPlayLength() : 0.f, Ground * MoveAlpha * (1.f - Jog) * Side[i]);
		Add(Jogs[i], Jogs[i] ? Stride * Jogs[i]->GetPlayLength() : 0.f, Ground * MoveAlpha * Jog * Side[i]);
	}
	Add(Moves.Fall, IdleTime, FallWeight);

	// ----- Фаза бою -----
	const EigruliaAttackPhase Phase = Enemy->GetAttackPhase();
	const int32 Attack = Enemy->GetAttackIndex();
	if (static_cast<uint8>(Phase) != LastPhase)
	{
		switch (Phase)
		{
		case EigruliaAttackPhase::Windup:
			// Замах одразу після удару = другий удар серії
			bSecondStrike = LastPhase == static_cast<uint8>(EigruliaAttackPhase::Strike) && !bSecondStrike;
			Clip = bSecondStrike ? Data->SecondAttackClip : Data->GetAttackClip(Attack);
			break;
		case EigruliaAttackPhase::Special:
		case EigruliaAttackPhase::Ritual:	Clip = Data->RitualClip; break;
		case EigruliaAttackPhase::Stunned:	Clip = Data->StunClip; break;
		case EigruliaAttackPhase::Signal:	Clip = Data->SignalClip; break;
		default: break;
		}
		LastPhase = static_cast<uint8>(Phase);
		PhaseTime = 0.f;
	}
	PhaseTime += DeltaSeconds;

	const float Duration = FMath::Max(Enemy->GetPhaseDuration(), 0.05f);
	const float TimeLeft = Duration - PhaseTime;
	EStage Stage = EStage::Guard;
	float PoseSpeed = 9.f;
	float WantedClipTime = ClipTime;
	bool bClip = Clip.Sequence != nullptr;
	switch (Phase)
	{
	case EigruliaAttackPhase::Windup:
		if (TimeLeft > ContactTime)
		{
			// Довгий замах = повільніший рух. Під кінець ворог завмирає із занесеною зброєю.
			// Перша хвиля темряви: меч над головою
			Stage = Data->ExtraAttacks.IsValidIndex(Attack - 1) && Data->ExtraAttacks[Attack - 1].bWave && !bSecondStrike ? EStage::Raise : EStage::Ready;
			PoseSpeed = 3.5f / FMath::Max(Duration - ContactTime, 0.1f);
			WantedClipTime = Clip.Ready * FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(PhaseTime / FMath::Max(Duration - ContactTime, 0.05f), 0.f, 1.f), 2.f);
		}
		else
		{
			Stage = EStage::Contact;
			PoseSpeed = 30.f;
			WantedClipTime = FMath::Lerp(Clip.Ready, Clip.Hit, 1.f - FMath::Clamp(TimeLeft / ContactTime, 0.f, 1.f));
		}
		break;
	case EigruliaAttackPhase::Strike:
		Stage = PhaseTime < 0.04f ? EStage::Contact : EStage::Follow;
		PoseSpeed = PhaseTime < 0.04f ? 40.f : 18.f;
		WantedClipTime = FMath::Lerp(Clip.Hit, Clip.End, FMath::Clamp(PhaseTime / Duration, 0.f, 1.f));
		break;
	case EigruliaAttackPhase::Recover:
		Stage = EStage::Slump;
		PoseSpeed = 5.f;
		break;
	case EigruliaAttackPhase::Stunned:
		Stage = EStage::Slump;
		WantedClipTime = PhaseTime;
		break;
	case EigruliaAttackPhase::Emerge:
		Stage = EStage::Raise;
		bClip = false;
		break;
	case EigruliaAttackPhase::Signal:
	case EigruliaAttackPhase::Ritual:
	case EigruliaAttackPhase::Special:
		Stage = EStage::Raise;
		WantedClipTime = PhaseTime;
		break;
	default:
		bClip = false;
		break;
	}
	if (bClip)
	{
		ClipTime = FMath::Min(WantedClipTime, Clip.Sequence->GetPlayLength());
	}
	ClipWeight = FMath::FInterpTo(ClipWeight, bClip ? 1.f : 0.f, DeltaSeconds, bClip ? 16.f : 7.f);
	Out.Action = { Clip.Sequence, ClipTime, ClipWeight * (1.f - MoveAlpha) * Ground }; // рушив, отже ноги біжать

	// ----- Руки -----
	float AimPitch = 0.f;
	if (const AActor* Aim = Enemy->GetTarget())
	{
		AimPitch = FMath::Clamp((Aim->GetActorLocation() - Enemy->GetActorLocation()).Rotation().Pitch, -50.0, 50.0);
	}
	FigruliaArmPose Wanted;
	switch (Data->WeaponStyle)
	{
	case EigruliaWeaponStyle::Halberd:	Wanted = HalberdPose(Stage, Attack); break;
	case EigruliaWeaponStyle::Bow:		Wanted = BowPose(Stage, AimPitch); break;
	case EigruliaWeaponStyle::Staff:	Wanted = StaffPose(Stage, Phase == EigruliaAttackPhase::Ritual); break;
	case EigruliaWeaponStyle::Daggers:	Wanted = DaggerPose(Stage, bSecondStrike); break;
	default:							Wanted = SwordPose(Stage, bSecondStrike); break;
	}
	if (Data->bHasShield)
	{
		// Ліва рука тримається за щит, де б він не був
		Wanted = WithLeft(Wanted, Enemy->GetShieldOffset() + FVector(-12, 4, 96));
	}
	if (Stage == EStage::Slump)
	{
		Wanted.Lean += FMath::Sin(IdleTime * 5.f) * 4.f; // хитається
	}
	Approach(Current, Wanted, bHasPose ? 1.f - FMath::Exp(-PoseSpeed * DeltaSeconds) : 1.f);
	bHasPose = true;
	Out.Arms = Current;
	Out.ArmsWeight = Data->bProceduralArms ? 1.f : 0.f;
	Out.RightFrame = GetGripFrame(Mesh, true);
	Out.LeftFrame = GetGripFrame(Mesh, false);
	Out.GripPose = Data->GripPose;

	// ----- Збирання обладунку -----
	RiseLeft = FMath::Max(RiseLeft - DeltaSeconds, 0.f);
	Out.RiseWeight = FMath::SmoothStep(0.f, 1.f, RiseLeft / RiseTime);
	if (Out.RiseWeight > 0.f)
	{
		Out.RisePose = RisePose;
	}
}

void FigruliaEnemyAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	CastChecked<UigruliaEnemyAnim>(InAnimInstance)->Compute(DeltaSeconds, State);
}

bool FigruliaEnemyAnimProxy::Evaluate(FPoseContext& Output)
{
	const auto Sample = [](const FigruliaEnemyAnimState::FLayer& Layer, FPoseContext& Into)
	{
		Into.ResetToRefPose();
		FAnimationPoseData PoseData(Into);
		// Зсув кореня прибираємо: персонажа рухає CharacterMovement
		Layer.Sequence->GetAnimationPose(PoseData, FAnimExtractContext(static_cast<double>(Layer.Time), true));
	};
	const auto Mix = [](FPoseContext& Base, FPoseContext& Top, float TopWeight)
	{
		FAnimationPoseData BaseData(Base);
		FAnimationPoseData TopData(Top);
		FAnimationRuntime::BlendTwoPosesTogetherInPlace(BaseData, TopData, 1.f - TopWeight);
	};

	Output.ResetToRefPose();
	float Total = 0.f;
	for (const FigruliaEnemyAnimState::FLayer& Layer : State.Layers)
	{
		const bool bFirst = Total <= 0.f;
		Total += Layer.Weight;
		if (bFirst)
		{
			Sample(Layer, Output);
			continue;
		}
		FPoseContext Other(Output);
		Sample(Layer, Other);
		Mix(Output, Other, Layer.Weight / Total);
	}
	if (State.Action.Sequence && State.Action.Weight > 0.01f)
	{
		FPoseContext Other(Output);
		Sample(State.Action, Other);
		Mix(Output, Other, FMath::Min(State.Action.Weight, 1.f));
	}
	Output.Pose.NormalizeRotations();

	if (State.ArmsWeight > 0.f)
	{
		ApplyArms(Output);
	}

	if (State.RiseWeight > 0.f)
	{
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		for (const FCompactPoseBoneIndex Index : Output.Pose.ForEachBoneIndex())
		{
			const FName Name = Bones.GetReferenceSkeleton().GetBoneName(Bones.MakeMeshPoseIndex(Index).GetInt());
			if (const FTransform* From = State.RisePose.Find(Name))
			{
				Output.Pose[Index].BlendWith(*From, State.RiseWeight);
			}
		}
		Output.Pose.NormalizeRotations();
	}
	return true;
}

void FigruliaEnemyAnimProxy::ApplyArms(FPoseContext& Output) const
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const auto Find = [&Bones](const TCHAR* Name)
	{
		const int32 Index = Bones.GetPoseBoneIndexForBoneName(FName(Name));
		return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
	};
	const FCompactPoseBoneIndex HandR = Find(TEXT("hand_r")), HandL = Find(TEXT("hand_l"));
	const FCompactPoseBoneIndex LowerR = Find(TEXT("lowerarm_r")), LowerL = Find(TEXT("lowerarm_l"));
	const FCompactPoseBoneIndex UpperR = Find(TEXT("upperarm_r")), UpperL = Find(TEXT("upperarm_l"));
	const FCompactPoseBoneIndex Spine1 = Find(TEXT("spine_01")), Spine3 = Find(TEXT("spine_03"));
	const FCompactPoseBoneIndex Neck = Find(TEXT("neck_01")), Pelvis = Find(TEXT("pelvis"));
	for (const FCompactPoseBoneIndex Index : { HandR, HandL, LowerR, LowerL, UpperR, UpperL, Spine1, Spine3, Neck, Pelvis })
	{
		if (Index == INDEX_NONE)
		{
			return; // інший скелет: лишаємо чисту анімацію
		}
	}

	// Пальці стиснуті на зброї
	if (State.GripPose)
	{
		FPoseContext Grip(Output);
		Grip.ResetToRefPose();
		FAnimationPoseData GripData(Grip);
		State.GripPose->GetAnimationPose(GripData, FAnimExtractContext(0.0, true));
		for (const FCompactPoseBoneIndex Index : Output.Pose.ForEachBoneIndex())
		{
			const bool bRight = Index != HandR && State.Arms.RightWeight > 0.5f && Bones.BoneIsChildOf(Index, HandR);
			const bool bLeft = Index != HandL && State.Arms.LeftGrip > 0.5f && Bones.BoneIsChildOf(Index, HandL);
			if (bRight || bLeft)
			{
				Output.Pose[Index] = Grip.Pose[Index];
			}
		}
	}

	FCSPose<FCompactPose> Space;
	Space.InitPose(Output.Pose);

	const FQuat Twist(FVector::UpVector, FMath::DegreesToRadians(State.Arms.Twist * 0.5f));
	const FQuat Lean(ToMesh(FVector::RightVector), FMath::DegreesToRadians(State.Arms.Lean * 0.5f));
	const auto Turn = [&Space](FCompactPoseBoneIndex Index, const FQuat& Delta)
	{
		FTransform Bone = Space.GetComponentSpaceTransform(Index);
		Bone.SetRotation((Delta * Bone.GetRotation()).GetNormalized());
		const FBoneTransform Change(Index, Bone);
		Space.LocalBlendCSBoneTransforms(MakeArrayView(&Change, 1), 1.f);
	};
	Turn(Spine1, Lean * Twist);
	Turn(Spine3, Lean * Twist);
	// Голова лишається повернутою до цілі
	Turn(Neck, FQuat(FVector::UpVector, FMath::DegreesToRadians(-State.Arms.Twist * 0.85f)));

	// Руки гойдаються разом із тілом
	const FVector Bob(0.f, 0.f, (Space.GetComponentSpaceTransform(Pelvis).GetLocation().Z - 93.f) * 0.8f);

	const auto Reach = [&](FCompactPoseBoneIndex Upper, FCompactPoseBoneIndex Lower, FCompactPoseBoneIndex Hand, const FVector& Goal,
		const FVector& Blade, const FTransform& Frame, float Side, float Weight, float GripWeight)
	{
		if (Weight < 0.01f)
		{
			return;
		}
		FTransform A = Space.GetComponentSpaceTransform(Upper);
		FTransform B = Space.GetComponentSpaceTransform(Lower);
		FTransform C = Space.GetComponentSpaceTransform(Hand);
		const FVector Elbow = A.GetLocation() + ToMesh(FVector(-25.f, Side * 45.f, -60.f));
		AnimationCore::SolveTwoBoneIK(A, B, C, Elbow, ToMesh(Goal) + Bob, false, 1.0, 1.0);
		if (GripWeight > 0.01f)
		{
			const FVector Forearm = (C.GetLocation() - B.GetLocation()).GetSafeNormal();
			const FQuat Held = FRotationMatrix::MakeFromZX(ToMesh(Blade), Forearm).ToQuat();
			C.SetRotation(FQuat::Slerp(C.GetRotation(), Held * Frame.GetRotation().Inverse(), GripWeight).GetNormalized());
		}
		const FBoneTransform Changes[3] = { FBoneTransform(Upper, A), FBoneTransform(Lower, B), FBoneTransform(Hand, C) };
		Space.LocalBlendCSBoneTransforms(MakeArrayView(Changes, 3), Weight * State.ArmsWeight);
	};
	const FigruliaArmPose& Arms = State.Arms;
	Reach(UpperL, LowerL, HandL, Arms.LeftHand, Arms.LeftBlade, State.LeftFrame, -1.f, Arms.LeftWeight, Arms.LeftGrip);
	Reach(UpperR, LowerR, HandR, Arms.RightHand, Arms.RightBlade, State.RightFrame, 1.f, Arms.RightWeight, 1.f);

	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(Space, Output.Pose);
}
