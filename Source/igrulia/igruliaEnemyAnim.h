// Анімація ворога без Animation Blueprint: біг і кроки беруться з анімацій у даних ворога,
// а руки зі зброєю стають у пози за фазою бою (замах, удар, ритуал). Тому рух завжди збігається з часом удару.
// Коли з'являться готові анімації атак, вони ставляться в дані, а пози рук вимикаються прапорцем bProceduralArms

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "igruliaEnemyData.h"
#include "igruliaEnemyAnim.generated.h"

/** Поза верху тіла. Простір персонажа: X вперед, Y вправо, Z вгору від підлоги (см) */
struct FigruliaArmPose
{
	FVector RightHand = FVector(5.f, 30.f, 90.f);
	FVector RightBlade = FVector::UpVector;
	FVector LeftHand = FVector(5.f, -30.f, 90.f);
	FVector LeftBlade = FVector::UpVector;

	/** 0 = рука рухається за звичайною анімацією */
	float RightWeight = 1.f;
	float LeftWeight = 0.f;

	/** 1 = ліва рука тримає зброю, 0 = тільки тягнеться в точку */
	float LeftGrip = 0.f;

	/** Поворот плечей (градуси, плюс = праве плече назад) і нахил уперед */
	float Twist = 0.f;
	float Lean = 0.f;
};

/** Усе, що потрібно для пози. Рахується в ігровому потоці, читається в анімаційному */
struct FigruliaEnemyAnimState
{
	struct FLayer
	{
		const UAnimSequence* Sequence = nullptr;
		float Time = 0.f;
		float Weight = 0.f;
	};
	TArray<FLayer, TInlineAllocator<12>> Layers;
	FLayer Action;
	FigruliaArmPose Arms;
	FTransform RightFrame;
	FTransform LeftFrame;
	const UAnimSequence* GripPose = nullptr;
	float ArmsWeight = 1.f;

	/** Поза, в якій лежав обладунок: з неї він збирається назад */
	TMap<FName, FTransform> RisePose;
	float RiseWeight = 0.f;
};

struct FigruliaEnemyAnimProxy : public FAnimInstanceProxy
{
	FigruliaEnemyAnimProxy() {}
	FigruliaEnemyAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	FigruliaEnemyAnimState State;

private:
	void ApplyArms(FPoseContext& Output) const;
};

UCLASS(Transient, NotBlueprintable)
class UigruliaEnemyAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Порахувати позу на цей кадр */
	void Compute(float DeltaSeconds, FigruliaEnemyAnimState& Out);

	/** Почати збирання з пози, в якій лежить обладунок */
	void BeginRise(TMap<FName, FTransform>&& FromPose);

	/** Точка хвата в просторі кістки руки: Z уздовж зброї, X уздовж пальців */
	static FTransform GetGripFrame(const USkeletalMeshComponent* Mesh, bool bRight);

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FigruliaEnemyAnimProxy(this); }

private:
	FigruliaArmPose Current;
	bool bHasPose = false;

	FVector2D SmoothVelocity = FVector2D::ZeroVector;
	float Stride = 0.f;
	float IdleTime = 0.f;
	float FallWeight = 0.f;

	uint8 LastPhase = 0;
	float PhaseTime = 0.f;
	bool bSecondStrike = false;

	UPROPERTY()
	FigruliaActionClip Clip;

	float ClipTime = 0.f;
	float ClipWeight = 0.f;

	TMap<FName, FTransform> RisePose;
	float RiseLeft = 0.f;
};
