// Те, що лишається в гравця назавжди, навіть після виходу з гри. Файл лежить на його комп'ютері (Saved/SaveGames/Profile.sav)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "igruliaStatus.h"
#include "igruliaProfile.generated.h"

UCLASS()
class UigruliaProfile : public USaveGame
{
	GENERATED_BODY()

public:
	/** Поглинуті сили, один біт на кожну */
	UPROPERTY()
	uint8 Absorbed = 0;

	static uint8 ToBit(EigruliaAbsorb Power) { return Power == EigruliaAbsorb::None ? 0 : 1 << (static_cast<uint8>(Power) - 1); }

	static uint8 LoadAbsorbed();
	static void SaveAbsorbed(uint8 Absorbed);
};
