#include "igruliaHUD.h"
#include "igruliaCharacter.h"
#include "igruliaAttributeSet.h"
#include "igruliaEnemy.h"
#include "AbilitySystemComponent.h"
#include "igruliaPlayerState.h"
#include "igruliaKael.h"
#include "igruliaNaomi.h"
#include "igruliaStatus.h"
#include "igruliaWaveDirector.h"
#include "igruliaGameState.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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

	DrawEnemies();
	DrawYard();
	DrawProgress(PlayerOwner->GetPlayerState<AigruliaPlayerState>());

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

	DrawHero(Character, PS, X, Y, Width);
	const FString States = Character->GetStatus()->Describe() + (Character->IsStunned() ? TEXT("STUNNED") : TEXT(""));
	if (!States.IsEmpty())
	{
		DrawText(States, FLinearColor(1.f, 0.6f, 0.2f), X, Y - 52.f, nullptr, 1.2f);
	}
	if (Character->IsAlive())
	{
		// Приціл
		const float X0 = Canvas->ClipX * 0.5f;
		const float Y0 = Canvas->ClipY * 0.5f;
		for (const float Side : { -1.f, 1.f })
		{
			// Темна підкладка, щоб приціл читався і на світлому
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), X0 + Side * 10.f - 5.f, Y0 - 2.f, 10.f, 4.f);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), X0 - 2.f, Y0 + Side * 10.f - 5.f, 4.f, 10.f);
			DrawRect(FLinearColor::White, X0 + Side * 10.f - 4.f, Y0 - 1.f, 8.f, 2.f);
			DrawRect(FLinearColor::White, X0 - 1.f, Y0 + Side * 10.f - 4.f, 2.f, 8.f);
		}
		DrawRect(FLinearColor::White, X0 - 1.f, Y0 - 1.f, 2.f, 2.f);
	}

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

void AigruliaHUD::DrawEnemies()
{
	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerOwner->GetPlayerViewPoint(ViewLocation, ViewRotation);

	for (TActorIterator<AigruliaEnemy> It(GetWorld()); It; ++It)
	{
		const UAbilitySystemComponent* ASC = It->GetAbilitySystemComponent();
		const FVector WorldPos = It->GetActorLocation() + FVector(0.f, 0.f, It->IsBroken() ? 40.f : It->IsElite() ? 170.f : 125.f);
		if (It->IsDead() || !ASC || FVector::Dist(ViewLocation, WorldPos) > 3000.f)
		{
			continue;
		}
		const FVector ScreenPos = Project(WorldPos, true);
		if (ScreenPos.Z <= 0.f
			|| GetWorld()->LineTraceTestByObjectType(ViewLocation, WorldPos, FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			continue; // за камерою або за стіною
		}

		if (It->IsBroken())
		{
			DrawText(TEXT("CORE!"), FLinearColor(0.8f, 0.4f, 1.f), ScreenPos.X - 25.f, ScreenPos.Y, nullptr, 1.3f);
			continue;
		}
		const float Health = ASC->GetNumericAttribute(UigruliaAttributeSet::GetHealthAttribute());
		const float MaxHealth = FMath::Max(ASC->GetNumericAttribute(UigruliaAttributeSet::GetMaxHealthAttribute()), 1.f);
		const float BarWidth = It->IsElite() ? 160.f : 70.f;
		DrawBar(ScreenPos.X - BarWidth * 0.5f, ScreenPos.Y, BarWidth, It->IsElite() ? 10.f : 6.f, Health / MaxHealth, FLinearColor(0.8f, 0.1f, 0.1f, 0.9f));
		if (It->IsElite())
		{
			DrawText(FString::Printf(TEXT("ELITE  %s"), igruliaAffix::GetName(It->GetAffix())), igruliaAffix::GetColor(It->GetAffix()),
				ScreenPos.X - 45.f, ScreenPos.Y - 20.f, nullptr, 1.1f);
		}
		const FString States = It->GetStatus()->Describe();
		if (!States.IsEmpty())
		{
			DrawText(States, FLinearColor(1.f, 0.8f, 0.4f), ScreenPos.X - BarWidth * 0.5f, ScreenPos.Y + 12.f);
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

void AigruliaHUD::DrawHero(const AigruliaCharacter* Character, const AigruliaPlayerState* State, float X, float Y, float Width)
{
	const UigruliaAttributeSet* Attributes = State->GetAttributeSet();
	const float Fraction = Attributes->GetMana() / FMath::Max(Attributes->GetMaxMana(), 1.f);
	if (State->GetHero() == EigruliaHero::Naomi)
	{
		DrawBar(X, Y + 64.f, Width, 16.f, Fraction, FLinearColor(0.1f, 0.35f, 1.f, 0.9f));
		DrawText(FString::Printf(TEXT("MANA %.0f"), Attributes->GetMana()), FLinearColor::White, X + 8.f, Y + 63.f, nullptr, 0.9f);
		DrawSpells(Character);
		return;
	}

	const UigruliaKaelComponent* Kael = Character->GetKael();
	DrawBar(X, Y + 64.f, Width, 16.f, Fraction, FLinearColor(0.75f, 0.1f, 0.6f, 0.9f));
	DrawText(FString::Printf(TEXT("ENERGY %.0f   R: overload"), Attributes->GetMana()), FLinearColor::White, X + 8.f, Y + 63.f, nullptr, 0.9f);
	const bool bDanger = Kael->GetCurse() > 75.f;
	DrawBar(X, Y - 18.f, Width, 10.f, Kael->GetCurse() / 100.f, bDanger ? FLinearColor(1.f, 0.f, 0.2f, 0.9f) : FLinearColor(0.35f, 0.f, 0.5f, 0.9f));
	DrawText(bDanger ? TEXT("CURSE !") : TEXT("CURSE"), FLinearColor(0.8f, 0.6f, 1.f), X + Width + 12.f, Y - 22.f, nullptr, 0.9f);
	if (Kael->IsHungry())
	{
		DrawCenteredText(TEXT("SCYTHE HUNGER"), Canvas->ClipY * 0.72f, FLinearColor(1.f, 0.1f, 0.3f), 1.6f);
	}
	if (!Kael->HasScythe())
	{
		DrawCenteredText(TEXT("Q: recall scythe"), Canvas->ClipY * 0.78f, FLinearColor(0.8f, 0.6f, 1.f), 1.1f);
	}
	if (Kael->IsBlocking())
	{
		DrawCenteredText(TEXT("BLOCK"), Canvas->ClipY * 0.82f, FLinearColor(0.9f, 0.8f, 0.3f), 1.1f);
	}
}

void AigruliaHUD::DrawRune(TCHAR Rune, float X, float Y, float Size, const FLinearColor& Color)
{
	// Печатка: розірване коло, пелюстка світла в бік руху і камінець навпроти
	const FVector2D Forward = Rune == TEXT('U') ? FVector2D(0, -1) : Rune == TEXT('D') ? FVector2D(0, 1) : Rune == TEXT('L') ? FVector2D(-1, 0) : FVector2D(1, 0);
	const FVector2D Side(-Forward.Y, Forward.X);
	const FVector2D Center(X + Size * 0.5f, Y + Size * 0.5f);
	const auto Point = [&](float Along, float Across)
	{
		return Center + (Forward * Along + Side * Across) * Size * 0.5f;
	};
	const auto Kite = [&](float Back, float Wide, float Front, float HalfWidth, const FLinearColor& Fill)
	{
		TArray<FCanvasUVTri> Triangles;
		for (const float Sign : { -1.f, 1.f })
		{
			FCanvasUVTri& Triangle = Triangles.AddDefaulted_GetRef();
			Triangle.V0_Pos = Point(Back, 0.f);
			Triangle.V1_Pos = Point(Wide, HalfWidth * Sign);
			Triangle.V2_Pos = Point(Front, 0.f);
			Triangle.V0_Color = Triangle.V1_Color = Triangle.V2_Color = Fill;
		}
		Canvas->K2_DrawTriangle(nullptr, Triangles);
	};

	Canvas->K2_DrawPolygon(nullptr, Center, FVector2D(Size * 0.5f), 24, FLinearColor(0.01f, 0.01f, 0.03f, 0.75f));
	const int32 Segments = 20;
	const float Gap = 0.75f; // пів розриву кола, радіани
	for (int32 i = 0; i < Segments; ++i)
	{
		const float From = Gap + (2.f * PI - 2.f * Gap) * i / Segments;
		const float To = Gap + (2.f * PI - 2.f * Gap) * (i + 1) / Segments;
		const FVector2D A = Point(FMath::Cos(From) * 0.86f, FMath::Sin(From) * 0.86f);
		const FVector2D B = Point(FMath::Cos(To) * 0.86f, FMath::Sin(To) * 0.86f);
		DrawLine(A.X, A.Y, B.X, B.Y, Color * 0.7f, FMath::Max(Size * 0.05f, 1.5f));
	}
	Kite(-0.25f, 0.3f, 1.f, 0.36f, Color);
	Kite(-0.72f, -0.54f, -0.36f, 0.16f, Color);
}

void AigruliaHUD::DrawSpells(const AigruliaCharacter* Character)
{
	const UigruliaNaomiComponent* Naomi = Character->GetNaomi();
	const float Middle = Canvas->ClipX * 0.5f;
	const float Y = Canvas->ClipY * 0.7f;
	if (const FigruliaSpell* Charged = Naomi->GetCharged())
	{
		DrawCenteredText(Charged->Name + TEXT("  -  LMB: cast, RMB: cancel"), Y, Charged->Color * 1.5f, 1.2f);
	}
	if (Naomi->IsMistake())
	{
		DrawCenteredText(TEXT("X"), Y + 30.f, FLinearColor::Red, 2.f);
	}
	if (!Naomi->IsEntering())
	{
		DrawText(TEXT("Hold CTRL + WASD: spells"), FLinearColor(0.7f, 0.8f, 1.f), 40.f, Canvas->ClipY - 190.f);
		return;
	}

	// Уведені руни
	const FString& Typed = Naomi->GetTyped();
	for (int32 i = 0; i < Typed.Len(); ++i)
	{
		DrawRune(Typed[i], Middle - Typed.Len() * 28.f + i * 56.f, Y + 30.f, 46.f, FLinearColor(0.6f, 0.8f, 1.f));
	}

	// Книга: підходящі комбінації світяться
	const UigruliaAttributeSet* Attributes = Character->GetAttributeSet();
	const float Left = Canvas->ClipX - 330.f;
	float Line = Canvas->ClipY * 0.32f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), Left - 12.f, Line - 10.f, 330.f, Naomi->GetSpells().Num() * 38.f + 16.f);
	for (const FigruliaSpell& Spell : Naomi->GetSpells())
	{
		const bool bFits = (Typed.IsEmpty() || Spell.Runes.StartsWith(Typed)) && Attributes && Attributes->GetMana() >= Spell.Mana;
		const FLinearColor Color = bFits ? Spell.Color * 1.3f : FLinearColor(0.3f, 0.3f, 0.3f);
		for (int32 i = 0; i < Spell.Runes.Len(); ++i)
		{
			DrawRune(Spell.Runes[i], Left + i * 32.f, Line, 29.f, bFits && i < Typed.Len() ? FLinearColor::White : Color);
		}
		DrawText(FString::Printf(TEXT("%s  %.0f"), *Spell.Name, Spell.Mana), Color, Left + 142.f, Line + 6.f);
		Line += 38.f;
	}
}

void AigruliaHUD::DrawProgress(const AigruliaPlayerState* State)
{
	if (!State || State->GetHero() == EigruliaHero::None)
	{
		return;
	}
	const bool bMage = State->GetHero() == EigruliaHero::Naomi;
	DrawText(FString::Printf(TEXT("%s   LVL %d"), bMage ? TEXT("NAOMI") : TEXT("KAEL"), State->GetLevel()), FLinearColor::White, 40.f, 30.f, nullptr, 1.3f);
	DrawBar(40.f, 60.f, 220.f, 8.f, static_cast<float>(State->GetXp()) / State->GetXpToNext(), FLinearColor(0.2f, 0.8f, 0.4f, 0.9f));
	float Y = 78.f;
	for (uint8 i = 0; i < static_cast<uint8>(EigruliaEcho::Count); ++i)
	{
		const EigruliaEcho Echo = static_cast<EigruliaEcho>(i);
		if (const int32 Stacks = State->GetEchoStacks(Echo))
		{
			DrawText(FString::Printf(TEXT("%s x%d"), *igruliaEcho::GetName(Echo, State->GetHero()), Stacks), igruliaEcho::GetColor(Echo), 40.f, Y);
			Y += 20.f;
		}
	}

	// Вибір після еліти: гра не зупиняється, вибрати можна будь-коли
	const TArray<EigruliaEcho>& Offer = State->GetOffer();
	if (Offer.IsEmpty())
	{
		return;
	}
	const float Width = 250.f;
	const float Gap = 18.f;
	float X = (Canvas->ClipX - Offer.Num() * Width - (Offer.Num() - 1) * Gap) * 0.5f;
	const float Top = 130.f;
	DrawCenteredText(TEXT("CHOOSE AN ECHO: 1 / 2 / 3"), Top - 34.f, FLinearColor(0.85f, 0.7f, 1.f), 1.3f);
	for (int32 i = 0; i < Offer.Num(); ++i)
	{
		const FLinearColor Color = igruliaEcho::GetColor(Offer[i]);
		DrawRect(FLinearColor(0.02f, 0.02f, 0.04f, 0.85f), X, Top, Width, 92.f);
		DrawRect(Color, X, Top, Width, 5.f);
		DrawText(FString::Printf(TEXT("%d. %s"), i + 1, *igruliaEcho::GetName(Offer[i], State->GetHero())), Color, X + 14.f, Top + 18.f, nullptr, 1.25f);
		DrawText(igruliaEcho::GetDescription(Offer[i], State->GetHero()), FLinearColor::White, X + 14.f, Top + 52.f);
		X += Width + Gap;
	}
}

void AigruliaHUD::DrawYard()
{
	const TActorIterator<AigruliaWaveDirector> It(GetWorld());
	if (!It)
	{
		return;
	}
	const FLinearColor Gold(1.f, 0.8f, 0.25f);
	FVector Goal = It->GetActorLocation();
	FString Text;
	switch (It->GetState())
	{
	case EigruliaYardState::Waiting:
		Text = TEXT("Reach the circle and hold it");
		break;
	case EigruliaYardState::Holding:
		Text = FString::Printf(TEXT("HOLD THE POINT  %.0f%%   wave %d%s"), It->GetProgress() * 100.f, It->GetWave(), It->IsHeld() ? TEXT("") : TEXT("   - return to the circle!"));
		DrawBar(Canvas->ClipX * 0.5f - 200.f, 58.f, 400.f, 12.f, It->GetProgress(), It->IsHeld() ? Gold : FLinearColor(0.5f, 0.5f, 0.5f));
		break;
	case EigruliaYardState::Portal:
		Text = TEXT("The portal is open: gather there");
		Goal = It->GetPortalLocation();
		break;
	default:
		DrawCenteredText(TEXT("YARD CLEARED"), Canvas->ClipY * 0.3f, Gold, 2.5f);
		return;
	}
	DrawCenteredText(Text, 28.f, Gold, 1.3f);

	const FVector Screen = Project(Goal + FVector(0.f, 0.f, 250.f), true);
	if (Screen.Z > 0.f && PlayerOwner->GetPawn() && !It->IsHeld())
	{
		DrawText(FString::Printf(TEXT("V  %.0f m"), FVector::Dist(Goal, PlayerOwner->GetPawn()->GetActorLocation()) / 100.f), Gold, Screen.X - 20.f, Screen.Y, nullptr, 1.2f);
	}
}
