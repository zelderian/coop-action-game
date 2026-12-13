// Ефект стартових атрибутів гравця: виставляє HP і витривалість.
// Щоб змінити числа без C++, створіть Blueprint-нащадка й укажіть його в PlayerState (Init Stats Effect)

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "igruliaGE_InitStats.generated.h"

UCLASS()
class UigruliaGE_InitStats : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UigruliaGE_InitStats();
};
