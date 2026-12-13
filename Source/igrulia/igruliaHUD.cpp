#include "igruliaHUD.h"
#include "igruliaCharacter.h"
#include "igruliaAttributeSet.h"
#include "Engine/Canvas.h"

void AigruliaHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	const AigruliaCharacter* Character = Cast<AigruliaCharacter>(GetOwningPawn());
	const UigruliaAttributeSet* Attributes = Character ? Character->GetAttributeSet() : nullptr;

	if (!Attributes)
	{
		DrawText(TEXT("RESPAWNING..."), FLinearColor::White, Canvas->ClipX * 0.5f - 70.f, Canvas->ClipY * 0.5f, nullptr, 1.5f);
		return;
	}

	const float X = 40.f;
	const float Y = Canvas->ClipY - 110.f;
	const float Width = 300.f;

	const float Health = Attributes->GetHealth();
	const float MaxHealth = FMath::Max(Attributes->GetMaxHealth(), 1.f);
	const float Stamina = Attributes->GetStamina();
	const float MaxStamina = FMath::Max(Attributes->GetMaxStamina(), 1.f);

	// HP
	DrawBar(X, Y, Width, 26.f, Health / MaxHealth, FLinearColor(0.8f, 0.1f, 0.1f, 0.9f));
	DrawText(FString::Printf(TEXT("HP %.0f / %.0f"), Health, MaxHealth), FLinearColor::White, X + 8.f, Y + 5.f);

	// Витривалість
	DrawBar(X, Y + 40.f, Width, 16.f, Stamina / MaxStamina, FLinearColor(0.9f, 0.8f, 0.1f, 0.9f));
}

void AigruliaHUD::DrawBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Color)
{
	// Тло і заповнення
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X - 2.f, Y - 2.f, Width + 4.f, Height + 4.f);
	DrawRect(Color, X, Y, Width * FMath::Clamp(Fraction, 0.f, 1.f), Height);
}
