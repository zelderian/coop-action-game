

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "igruliaHUD.generated.h"

UCLASS()
class AigruliaHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Color);
};
