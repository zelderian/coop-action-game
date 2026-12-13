#include "igruliaHUD.h"
#include "igruliaCharacter.h"
#include "igruliaAttributeSet.h"
#include "igruliaPlayerState.h"
#include "igruliaGameState.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void AigruliaHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas || !PlayerOwner)
	{
		return;
	}

	const AigruliaGameState* GameState = GetWorld()->GetGameState<AigruliaGameState>();
	if (GameState && GameState->bRunLost)
	{
		DrawCenteredText(TEXT("RUN FAILED"), Canvas->ClipY * 0.3f, FLinearColor::Red, 2.5f);
	}

	const AigruliaCharacter* Character = Cast<AigruliaCharacter>(GetOwningPawn());

	// Немає тіла: остаточна смерть (дивимось очима напарника)
	if (!Character)
	{
		DrawCenteredText(TEXT("DEAD - waiting for revive"), Canvas->ClipY * 0.5f, FLinearColor::White, 1.5f);
		return;
	}

	DrawDownedAllies(Character);

	// GAS живе в PlayerState, тож атрибути беремо звідти
	const AigruliaPlayerState* PS = PlayerOwner->GetPlayerState<AigruliaPlayerState>();
	const UigruliaAttributeSet* Attributes = PS ? PS->GetAttributeSet() : nullptr;
	if (!Attributes)
	{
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

	// Власний нокаут
	if (Character->IsDowned())
	{
		const float CenterY = Canvas->ClipY * 0.5f;
		DrawCenteredText(FString::Printf(TEXT("DOWNED  %.0f s"), FMath::Max(Character->GetBleedOutRemaining(), 0.f)),
			CenterY, FLinearColor(1.f, 0.3f, 0.3f), 2.f);

		if (Character->IsBeingRevived())
		{
			DrawCenteredText(TEXT("Being revived..."), CenterY + 45.f, FLinearColor::White, 1.2f);
			DrawBar(Canvas->ClipX * 0.5f - 150.f, CenterY + 75.f, 300.f, 12.f,
				Character->GetReviveProgress() / FMath::Max(Character->GetReviveDuration(), 0.01f), FLinearColor::Green);
		}
		else
		{
			DrawCenteredText(TEXT("Wait for a teammate"), CenterY + 45.f, FLinearColor::White, 1.2f);
		}
	}
}

void AigruliaHUD::DrawDownedAllies(const AigruliaCharacter* LocalCharacter)
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (!GameState)
	{
		return;
	}

	for (APlayerState* OtherState : GameState->PlayerArray)
	{
		const AigruliaCharacter* Other = OtherState ? OtherState->GetPawn<AigruliaCharacter>() : nullptr;
		if (!Other || Other == LocalCharacter || !Other->IsDowned())
		{
			continue;
		}

		const FVector WorldPos = Other->GetActorLocation() + FVector(0.f, 0.f, 120.f);
		const FVector ScreenPos = Project(WorldPos, true);
		if (ScreenPos.Z <= 0.f)
		{
			continue; // за камерою
		}

		const FString Label = FString::Printf(TEXT("DOWNED %.0f s"), FMath::Max(Other->GetBleedOutRemaining(), 0.f));
		DrawText(Label, FLinearColor(1.f, 0.3f, 0.3f), ScreenPos.X - 50.f, ScreenPos.Y, nullptr, 1.2f);

		if (Other->IsBeingRevived())
		{
			DrawBar(ScreenPos.X - 50.f, ScreenPos.Y + 22.f, 100.f, 8.f,
				Other->GetReviveProgress() / FMath::Max(Other->GetReviveDuration(), 0.01f), FLinearColor::Green);
		}
		else if (LocalCharacter->IsAlive()
			&& FVector::Dist(LocalCharacter->GetActorLocation(), Other->GetActorLocation()) <= Other->GetReviveRadius())
		{
			DrawText(TEXT("Hold E to revive"), FLinearColor::White, ScreenPos.X - 55.f, ScreenPos.Y + 22.f);
		}
	}
}

void AigruliaHUD::DrawBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Color)
{
	// Тло і заповнення
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X - 2.f, Y - 2.f, Width + 4.f, Height + 4.f);
	DrawRect(Color, X, Y, Width * FMath::Clamp(Fraction, 0.f, 1.f), Height);
}

void AigruliaHUD::DrawCenteredText(const FString& Text, float Y, const FLinearColor& Color, float Scale)
{
	float TextWidth = 0.f;
	float TextHeight = 0.f;
	GetTextSize(Text, TextWidth, TextHeight, nullptr, Scale);
	DrawText(Text, Color, (Canvas->ClipX - TextWidth) * 0.5f, Y, nullptr, Scale);
}
