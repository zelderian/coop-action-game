// Простий HUD на Canvas: смужки HP і витривалості, стан нокауту, підказки підйому

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "igruliaHUD.generated.h"

class AigruliaCharacter;
class AigruliaPlayerState;

UCLASS()
class AigruliaHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Color);
	void DrawCenteredText(const FString& Text, float Y, const FLinearColor& Color, float Scale);

	/** Смужки HP і напис ядра над ворогами, яких видно */
	void DrawEnemies();

	/** Асасин виходить за спиною: очі на колі навколо прицілу показують, з якого боку */
	void DrawAmbush(const AigruliaCharacter* Character);

	/** Шкали героя: енергія й прокляття Каэля або мана Наомі */
	void DrawHero(const AigruliaCharacter* Character, const AigruliaPlayerState* State, float X, float Y, float Width);

	/** Руни, книга заклинань і заряджене заклинання Наомі */
	void DrawSpells(const AigruliaCharacter* Character);
	void DrawRune(TCHAR Rune, float X, float Y, float Size, const FLinearColor& Color);

	/** Рівень, відлуння і вибір 1 з 3 */
	void DrawProgress(const AigruliaPlayerState* State);

	/** Велика смуга HP стража або боса і його репліки. true = намальовано */
	bool DrawBoss();

	/** Утримання точки у дворі фортеці */
	void DrawYard();

	/** Написи над напарниками в нокауті */
	void DrawDownedAllies(const AigruliaCharacter* LocalCharacter);
};
