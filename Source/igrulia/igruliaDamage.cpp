#include "igruliaDamage.h"
#include "igruliaGE_Damage.h"
#include "igruliaAttributeSet.h"
#include "igruliaBalance.h"
#include "igruliaCharacter.h"
#include "igruliaEnemy.h"
#include "igruliaGameMode.h"
#include "igruliaPlayerState.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"

void igruliaDamage::Apply(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Damage, const FGameplayTag& Type, bool bFromStatus)
{
	if (!Source || !Target || Damage <= 0.f)
	{
		return;
	}
	const FGameplayEffectSpecHandle Spec = Source->MakeOutgoingSpec(UigruliaGE_Damage::StaticClass(), 1.f, Source->MakeEffectContext());
	if (Spec.IsValid())
	{
		Spec.Data->AddDynamicAssetTag(Type);
		if (bFromStatus)
		{
			Spec.Data->AddDynamicAssetTag(igruliaTags::DamageStatus());
		}
		Spec.Data->SetSetByCallerMagnitude(igruliaTags::DataDamage(), -Damage);
		Source->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), Target);
	}
}

bool igruliaDamage::Hit(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Damage, const FGameplayTag& Type,
	EigruliaStatus Status, float StatusPower)
{
	if (!Source || !Target || Target->HasMatchingGameplayTag(igruliaTags::StateDead()))
	{
		return false;
	}

	const bool bAllies = igruliaTags::AreAllies(Source, Target);
	const AigruliaPlayerState* Player = Cast<AigruliaPlayerState>(Source->GetOwnerActor());
	if (bAllies)
	{
		// Вороги одне одного не б'ють, а по своїх гравцях проходить частка шкоди
		const AigruliaGameMode* GameMode = Target->GetWorld()->GetAuthGameMode<AigruliaGameMode>();
		Damage *= Player && GameMode ? GameMode->GetFriendlyFireScale() : 0.f;
	}
	else if (Player)
	{
		Damage *= Player->GetDamageScale();
		AigruliaCharacter* Hidden = Cast<AigruliaCharacter>(Source->GetAvatarActor());
		if (Hidden && Hidden->IsVeiled())
		{
			Damage *= UigruliaBalance::Get().VeilAmbush;
			Hidden->SetVeil(0.f); // ударив, отже його видно
		}
	}
	if (Damage <= 0.f)
	{
		return false;
	}

	const FGameplayAttribute Health = UigruliaAttributeSet::GetHealthAttribute();
	const float Before = Target->GetNumericAttribute(Health);
	Apply(Source, Target, Damage, Type);
	if (Target->GetNumericAttribute(Health) >= Before)
	{
		return false;
	}

	AActor* Victim = Target->GetAvatarActor();
	UigruliaStatusComponent* Statuses = Victim ? Victim->FindComponentByClass<UigruliaStatusComponent>() : nullptr;
	if (Statuses && !bAllies)
	{
		Statuses->Add(Status, Source, StatusPower);
		if (Player)
		{
			for (const EigruliaAffix Affix : { EigruliaAffix::Fire, EigruliaAffix::Frost, EigruliaAffix::Bleed })
			{
				const float Power = Player->GetAffixPower(Affix);
				if (Power > 0.f)
				{
					Statuses->Add(igruliaAffix::GetStatus(Affix), Source, Power);
				}
			}
		}
		else if (const AigruliaEnemy* Enemy = Cast<AigruliaEnemy>(Source->GetAvatarActor()))
		{
			Statuses->Add(igruliaAffix::GetStatus(Enemy->GetAffix()), Source);
		}
	}
	return true;
}

int32 igruliaDamage::Explode(AActor* Causer, UAbilitySystemComponent* Source, const FVector& Center, float Radius, float Damage,
	const FGameplayTag& Type, EigruliaStatus Status, AActor* Ignore)
{
	if (!Causer || !Source)
	{
		return 0;
	}
	UWorld* World = Causer->GetWorld();
	TArray<FOverlapResult> Found;
	World->OverlapMultiByChannel(Found, Center, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Radius));

	int32 Hits = 0;
	TSet<AActor*> Processed;
	Processed.Add(Ignore);
	Processed.Add(Source->GetAvatarActor()); // власний вибух не шкодить
	for (const FOverlapResult& Result : Found)
	{
		AActor* Victim = Result.GetActor();
		bool bSeen = false;
		Processed.Add(Victim, &bSeen);
		UAbilitySystemComponent* Target = bSeen ? nullptr : UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Victim);
		if (!Target || World->LineTraceTestByObjectType(Center + FVector(0.f, 0.f, 40.f), Victim->GetActorLocation(),
			FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			continue;
		}
		if (Hit(Source, Target, Damage, Type, Status) && !igruliaTags::AreAllies(Source, Target))
		{
			++Hits;
		}
	}
	return Hits;
}
