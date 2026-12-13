// Простий HUD на Canvas: смужки HP і витривалості, стан нокауту, підказки підйому

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "igruliaHUD.generated.h"

class AigruliaCharacter;

UCLASS()
class AigruliaHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Color);
	void DrawCenteredText(const FString& Text, float Y, const FLinearColor& Color, float Scale);

	/** Написи над напарниками в нокауті */
	void DrawDownedAllies(const AigruliaCharacter* LocalCharacter);
};
