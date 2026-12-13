#include "igruliaGA_BasicAttack.h"
#include "igrulia.h"
#include "igruliaGE_Damage.h"
#include "igruliaTags.h"
#include "igruliaGameMode.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

UigruliaGA_BasicAttack::UigruliaGA_BasicAttack()
{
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
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	DoHitCheck();

	// Поки триває удар, повторно бити не можна
	UAbilityTask_WaitDelay* Task = UAbilityTask_WaitDelay::WaitDelay(this, Duration);
	Task->OnFinish.AddDynamic(this, &UigruliaGA_BasicAttack::OnAttackFinished);
	Task->ReadyForActivation();
}

void UigruliaGA_BasicAttack::OnAttackFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UigruliaGA_BasicAttack::DoHitCheck()
{
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Avatar)
	{
		return;
	}

	UWorld* World = Avatar->GetWorld();
	const bool bServer = Avatar->HasAuthority();

	// Напрямок удару: куди дивиться камера (тільки поворот по горизонталі)
	FVector Direction = Avatar->GetActorForwardVector();
	if (const APawn* Pawn = Cast<APawn>(Avatar))
	{
		if (const AController* Controller = Pawn->GetController())
		{
			Direction = FRotator(0.f, Controller->GetControlRotation().Yaw, 0.f).Vector();
		}
	}

	const FVector Start = Avatar->GetActorLocation() + Direction * 50.f;
	const FVector End = Avatar->GetActorLocation() + Direction * Range;

#if ENABLE_DRAW_DEBUG
	// Жовта сфера = клієнт (миттєво), червона = сервер (після затримки мережі)
	DrawDebugSphere(World, End, Radius, 12, bServer ? FColor::Red : FColor::Yellow, false, 0.4f);
#endif

	// ----- Далі тільки сервер -----
	if (!bServer)
	{
		return;
	}

	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BasicAttack), false, Avatar);
	World->SweepMultiByChannel(Hits, Start, End, FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeSphere(Radius), Params);

	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();

	TSet<AActor*> Processed;
	for (const FHitResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (!Target || Target == Avatar || Processed.Contains(Target))
		{
			continue;
		}
		Processed.Add(Target);

		UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
		if (!SourceASC || !TargetASC || TargetASC->HasMatchingGameplayTag(igruliaTags::StateDead()))
		{
			continue;
		}

		// Шкода по своїх: правило й множник задає GameMode (є тільки на сервері)
		float FinalDamage = Damage;
		if (igruliaTags::AreAllies(SourceASC, TargetASC))
		{
			const AigruliaGameMode* GameMode = World->GetAuthGameMode<AigruliaGameMode>();
			FinalDamage *= GameMode ? GameMode->GetFriendlyFireScale() : 0.f;
			if (FinalDamage <= 0.f)
			{
				continue;
			}
		}

		FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(UigruliaGE_Damage::StaticClass(), 1.f);
		if (Spec.IsValid())
		{
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s hits %s for %.0f"),
				*GetNameSafe(Avatar), *GetNameSafe(Target), FinalDamage);
			Spec.Data->SetSetByCallerMagnitude(igruliaTags::DataDamage(), -FinalDamage);
			SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), TargetASC);
		}
	}
}
