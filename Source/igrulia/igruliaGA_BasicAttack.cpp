#include "igruliaGA_BasicAttack.h"
#include "igrulia.h"
#include "igruliaCharacter.h"
#include "igruliaDamage.h"
#include "igruliaTags.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Animation/AnimSequence.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"

UigruliaGA_BasicAttack::UigruliaGA_BasicAttack()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	// За цим тегом персонаж запускає атаку
	SetAssetTags(FGameplayTagContainer(igruliaTags::AttackBasic()));

	// У нокауті й мертвим бити не можна (теги реплікуються, тож клієнт теж не спробує)
	ActivationBlockedTags.AddTag(igruliaTags::StateDowned());
	ActivationBlockedTags.AddTag(igruliaTags::StateDead());
}

void UigruliaGA_BasicAttack::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	AigruliaCharacter* Hero = Cast<AigruliaCharacter>(GetAvatarActorFromActorInfo());
	if (!Hero || !Hero->CanAct() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	Move = Hero->NextAttackMove();

	// Удар іде туди, куди дивиться камера
	Hero->SetActorRotation(FRotator(0.f, Hero->GetBaseAimRotation().Yaw, 0.f));
	if (Move.Sequence)
	{
		// Анімація підганяється під час удару
		const float Rate = FMath::Max(Move.AnimHit - Move.AnimStart, 0.05f) / FMath::Max(Move.HitTime, 0.05f);
		GetAbilitySystemComponentFromActorInfo()->PlaySlotAnimationAsDynamicMontage(this, ActivationInfo, Move.Sequence,
			TEXT("DefaultSlot"), 0.06f, 0.15f, Rate, Move.AnimStart);
	}

	UAbilityTask_WaitDelay* HitTask = UAbilityTask_WaitDelay::WaitDelay(this, Move.HitTime);
	HitTask->OnFinish.AddDynamic(this, &UigruliaGA_BasicAttack::OnHitMoment);
	HitTask->ReadyForActivation();

	// Поки триває удар, повторно бити не можна
	UAbilityTask_WaitDelay* EndTask = UAbilityTask_WaitDelay::WaitDelay(this, Move.Duration);
	EndTask->OnFinish.AddDynamic(this, &UigruliaGA_BasicAttack::OnAttackFinished);
	EndTask->ReadyForActivation();
}

void UigruliaGA_BasicAttack::OnAttackFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UigruliaGA_BasicAttack::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (ASC && ASC->GetAnimatingAbility() == this)
	{
		ASC->CurrentMontageStop(0.15f);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UigruliaGA_BasicAttack::OnHitMoment()
{
	AigruliaCharacter* Hero = Cast<AigruliaCharacter>(GetAvatarActorFromActorInfo());
	if (!Hero || !Hero->HasAuthority() || !Hero->CanAct())
	{
		return;
	}

	UWorld* World = Hero->GetWorld();
	const FVector Center = Hero->GetActorLocation();
	const FVector Direction = FRotator(0.f, Hero->GetBaseAimRotation().Yaw, 0.f).Vector();
	TArray<FOverlapResult> Found;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BasicAttack), false, Hero);
	World->OverlapMultiByChannel(Found, Center, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Move.Reach), Params);

	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(Move.HalfAngle));
	TSet<AActor*> Processed;
	int32 Hits = 0;
	for (const FOverlapResult& Result : Found)
	{
		AActor* Target = Result.GetActor();
		UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
		if (!TargetASC || Processed.Contains(Target))
		{
			continue;
		}
		Processed.Add(Target);

		const FVector ToTarget = Target->GetActorLocation() - Center;
		const bool bClose = ToTarget.Size2D() < 80.f; // упритул кут не важливий
		if (FMath::Abs(ToTarget.Z) > 170.f || (!bClose && FVector::DotProduct(Direction, ToTarget.GetSafeNormal2D()) < MinDot)
			|| World->LineTraceTestByObjectType(Center, Target->GetActorLocation(), FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			continue;
		}

		const bool bAlly = igruliaTags::AreAllies(SourceASC, TargetASC);
		if (igruliaDamage::Hit(SourceASC, TargetASC, Move.Damage, igruliaTags::DamagePhysical()))
		{
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s hits %s, move %.0f"), *Hero->GetName(), *Target->GetName(), Move.Damage);
			Hits += !bAlly;
		}
	}
	Hero->HandleAttackHits(Hits);
}
