// Ефект шкоди: миттєво змінює Health на значення, яке передає навичка (SetByCaller, тег Data.Damage)

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "igruliaGE_Damage.generated.h"

UCLASS()
class UigruliaGE_Damage : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UigruliaGE_Damage();
};
