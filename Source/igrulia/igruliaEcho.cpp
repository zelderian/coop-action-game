#include "igruliaEcho.h"
#include "igruliaBalance.h"

FString igruliaEcho::GetName(EigruliaEcho Echo, EigruliaHero Hero)
{
	const bool bMage = Hero == EigruliaHero::Naomi;
	switch (Echo)
	{
	case EigruliaEcho::Fire:		return TEXT("Echo of Fire");
	case EigruliaEcho::Frost:		return TEXT("Echo of Frost");
	case EigruliaEcho::Bleed:		return TEXT("Echo of Blood");
	case EigruliaEcho::Strength:	return TEXT("Strength");
	case EigruliaEcho::Vitality:	return TEXT("Vitality");
	case EigruliaEcho::Endurance:	return TEXT("Endurance");
	case EigruliaEcho::Reaping:		return TEXT("Reaping");
	case EigruliaEcho::Skill:		return bMage ? TEXT("Rune Mastery") : TEXT("Scythe Mastery");
	case EigruliaEcho::Resource:	return bMage ? TEXT("Deep Well") : TEXT("Fury");
	default:						return TEXT("");
	}
}

FString igruliaEcho::GetDescription(EigruliaEcho Echo, EigruliaHero Hero)
{
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	const bool bMage = Hero == EigruliaHero::Naomi;
	const auto Percent = [](float Value) { return FMath::RoundToInt(Value * 100.f); };
	switch (Echo)
	{
	case EigruliaEcho::Fire:		return TEXT("Your hits burn");
	case EigruliaEcho::Frost:		return TEXT("Your hits slow");
	case EigruliaEcho::Bleed:		return TEXT("Your hits cause bleeding");
	case EigruliaEcho::Strength:	return FString::Printf(TEXT("+%d%% damage"), Percent(Balance.EchoDamage));
	case EigruliaEcho::Vitality:	return FString::Printf(TEXT("+%.0f max HP"), Balance.EchoHealth);
	case EigruliaEcho::Endurance:	return FString::Printf(TEXT("+%.0f max stamina"), Balance.EchoStamina);
	case EigruliaEcho::Reaping:		return FString::Printf(TEXT("+%.0f HP for each kill"), Balance.EchoHealOnKill);
	case EigruliaEcho::Skill:
		return FString::Printf(TEXT("+%d%% %s"), Percent(Balance.EchoSkill), bMage ? TEXT("spell damage") : TEXT("throw and overload"));
	case EigruliaEcho::Resource:
		return FString::Printf(TEXT("+%d%% %s"), Percent(Balance.EchoResource), bMage ? TEXT("mana regeneration") : TEXT("energy from hits"));
	default:						return TEXT("");
	}
}

FLinearColor igruliaEcho::GetColor(EigruliaEcho Echo)
{
	switch (Echo)
	{
	case EigruliaEcho::Fire:	return igruliaAffix::GetColor(EigruliaAffix::Fire);
	case EigruliaEcho::Frost:	return igruliaAffix::GetColor(EigruliaAffix::Frost);
	case EigruliaEcho::Bleed:	return igruliaAffix::GetColor(EigruliaAffix::Bleed);
	case EigruliaEcho::Skill:
	case EigruliaEcho::Resource: return FLinearColor(0.6f, 0.25f, 1.f);
	default:					return FLinearColor(0.9f, 0.75f, 0.2f);
	}
}
