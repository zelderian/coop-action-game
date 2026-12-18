// Відлуння: сильне підсилення до кінця забігу. Після кожної переможеної еліти кожен гравець вибирає 1 з 3

#pragma once

#include "CoreMinimal.h"
#include "igruliaStatus.h"
#include "igruliaEcho.generated.h"

UENUM(BlueprintType)
enum class EigruliaEcho : uint8
{
	Fire,		// афікси на атаках, той самий набір, що в еліт
	Frost,
	Bleed,
	Strength,	// стати
	Vitality,
	Endurance,
	Reaping,
	Skill,		// навички героя
	Resource,
	Count UMETA(Hidden)
};

/** Герой. Вибір прив'язаний до гравця, а не до тіла */
UENUM(BlueprintType)
enum class EigruliaHero : uint8
{
	None,
	Kael,
	Naomi
};

namespace igruliaEcho
{
	inline EigruliaEcho FromAffix(EigruliaAffix Affix)
	{
		return Affix == EigruliaAffix::Frost ? EigruliaEcho::Frost : Affix == EigruliaAffix::Bleed ? EigruliaEcho::Bleed : EigruliaEcho::Fire;
	}

	FString GetName(EigruliaEcho Echo, EigruliaHero Hero);
	FString GetDescription(EigruliaEcho Echo, EigruliaHero Hero);
	FLinearColor GetColor(EigruliaEcho Echo);
}
