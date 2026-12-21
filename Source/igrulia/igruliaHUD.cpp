#include "igruliaHUD.h"
#include "igruliaBalance.h"
#include "igruliaCharacter.h"
#include "igruliaAttributeSet.h"
#include "igruliaEnemy.h"
#include "AbilitySystemComponent.h"
#include "igruliaPlayerState.h"
#include "igruliaKael.h"
#include "igruliaLantern.h"
#include "igruliaMagister.h"
#include "igruliaNaomi.h"
#include "igruliaStatus.h"
#include "igruliaWaveDirector.h"
#include "igruliaGameState.h"
#include "Engine/Canvas.h"
#include "GameFramework/CharacterMovementComponent.h"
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
		DrawCenteredText(TEXT("RUN FAILED"), Canvas->ClipY * 0.4f, FLinearColor::Red, 2.5f);
	}
	if (GameState && (GameState->bRunLost || GameState->bRunWon))
	{
		DrawCenteredText(PlayerOwner->HasAuthority() ? TEXT("ENTER: start a new run") : TEXT("The host can start a new run"),
			Canvas->ClipY * 0.4f + 60.f, FLinearColor::White, 1.2f);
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
	DrawAmbush(Character);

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
		const float CenterY = Canvas->ClipY * 0.54f;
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
		if (It->IsDead() || It->IsVanished() || !It->GetData()->Title.IsEmpty() || !ASC || FVector::Dist(ViewLocation, WorldPos) > 3000.f)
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

void AigruliaHUD::DrawAmbush(const AigruliaCharacter* Character)
{
	for (TActorIterator<AigruliaEnemy> It(GetWorld()); It; ++It)
	{
		if (It->GetAttackPhase() != EigruliaAttackPhase::Emerge || It->GetTarget() != Character)
		{
			continue;
		}
		const FVector ToEnemy = It->GetActorLocation() - Character->GetActorLocation();
		const float Angle = FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(PlayerOwner->GetControlRotation().Yaw, ToEnemy.Rotation().Yaw));
		const FVector2D Center(Canvas->ClipX * 0.5f + FMath::Sin(Angle) * Canvas->ClipY * 0.22f, Canvas->ClipY * 0.5f - FMath::Cos(Angle) * Canvas->ClipY * 0.22f);
		const float Open = 0.75f + 0.25f * FMath::Sin(GetWorld()->GetTimeSeconds() * 22.f);
		TArray<FCanvasUVTri> Triangles;
		for (const float Side : { -1.f, 1.f })
		{
			// Розкосі очі: внутрішній кут нижче за зовнішній
			const FVector2D Inner = Center + FVector2D(Side * 8.f, 7.f);
			const FVector2D Outer = Center + FVector2D(Side * 44.f, -9.f);
			for (const float Lid : { -9.f, 11.f })
			{
				FCanvasUVTri& Triangle = Triangles.AddDefaulted_GetRef();
				Triangle.V0_Pos = Inner;
				Triangle.V1_Pos = Center + FVector2D(Side * 26.f, Lid * Open);
				Triangle.V2_Pos = Outer;
				Triangle.V0_Color = Triangle.V1_Color = Triangle.V2_Color = FLinearColor(0.75f, 0.2f, 1.f);
			}
		}
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), Center.X - 54.f, Center.Y - 18.f, 108.f, 36.f);
		Canvas->K2_DrawTriangle(nullptr, Triangles);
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
	DrawText(FString::Printf(TEXT("ENERGY %.0f"), Attributes->GetMana()), FLinearColor::White, X + 8.f, Y + 63.f, nullptr, 0.9f);
	const bool bDanger = Kael->GetCurse() > 75.f;
	DrawBar(X, Y - 18.f, Width, 10.f, Kael->GetCurse() / 100.f, bDanger ? FLinearColor(1.f, 0.f, 0.2f, 0.9f) : FLinearColor(0.35f, 0.f, 0.5f, 0.9f));
	DrawText(bDanger ? TEXT("CURSE !") : TEXT("CURSE"), FLinearColor(0.8f, 0.6f, 1.f), X + Width + 12.f, Y - 22.f, nullptr, 0.9f);
	if (Kael->IsHungry())
	{
		DrawCenteredText(TEXT("SCYTHE HUNGER"), Canvas->ClipY * 0.72f, FLinearColor(1.f, 0.1f, 0.3f), 1.6f);
	}
	if (!Kael->HasScythe())
	{
		DrawCenteredText(Kael->GetStepCooldown() <= 0.f && Kael->IsScytheInStepRange() ? TEXT("CTRL: step to scythe    Q: recall / pull") : TEXT("Q: recall / pull"), Canvas->ClipY * 0.78f, FLinearColor(0.8f, 0.6f, 1.f), 1.1f);
	}
	if (Kael->IsInfused())
	{
		DrawBar(X, Y + 84.f, Width, 6.f, Kael->GetInfusedLeft() / UigruliaBalance::Get().InfuseTime, FLinearColor(1.f, 0.2f, 0.7f, 0.9f));
	}
	if (!Kael->GetCallout().IsEmpty())
	{
		DrawCenteredText(Kael->GetCallout(), Canvas->ClipY * 0.36f, FLinearColor(1.f, 0.85f, 0.3f), 1.5f);
	}

	// Прийоми: сірий = зараз не вистачає ресурсу
	const UigruliaBalance& Balance = UigruliaBalance::Get();
	const bool bHand = Kael->HasScythe();
	const bool bAir = Character->GetCharacterMovement()->IsFalling();
	TArray<TPair<FString, bool>> Skills = {
		{ bHand ? TEXT("Q  throw scythe") : TEXT("Q  recall / pull enemy"), true },
		{ bHand ? FString(TEXT("CTRL  plunge (in air)")) : Kael->GetStepCooldown() > 0.f ? FString::Printf(TEXT("CTRL  step  %.0f s"), FMath::CeilToFloat(Kael->GetStepCooldown()))
			: FString(Kael->IsScytheInStepRange() ? TEXT("CTRL  step to scythe") : TEXT("CTRL  step: too far")),
			bHand ? bAir && Kael->GetPlungeCooldown() <= 0.f : Character->GetStamina() >= Balance.StepCost && Kael->GetStepCooldown() <= 0.f && Kael->IsScytheInStepRange() },
		{ FString::Printf(TEXT("R  overload %.0f"), Balance.OverloadCost), Attributes->GetMana() >= Balance.OverloadCost },
		{ FString::Printf(TEXT("hold R  infuse %.0f"), Balance.InfuseCost), Attributes->GetMana() >= Balance.InfuseCost },
		{ TEXT("SHIFT  dodge (also in air)"), Character->GetStamina() >= Balance.DodgeCost } };
	const auto AddPower = [&](const TCHAR* Name, float Cost, float Cooldown, bool bReady)
	{
		Skills.Emplace(Cooldown > 0.f ? FString::Printf(TEXT("%s  %.0f s"), Name, FMath::CeilToFloat(Cooldown)) : FString::Printf(TEXT("%s  %.0f"), Name, Cost),
			bReady && Cooldown <= 0.f && Attributes->GetMana() >= Cost);
	};
	if (State->HasAbsorbed(EigruliaAbsorb::DarkWave))
	{
		AddPower(TEXT("F  dark wave"), Balance.WaveCost, Kael->GetWaveCooldown(), bHand);
	}
	if (State->HasAbsorbed(EigruliaAbsorb::Shadow))
	{
		AddPower(TEXT("C  shadow dash"), Balance.ShadowDashCost, Kael->GetShadowCooldown(), true);
	}
	const float Top = Canvas->ClipY - 38.f - Skills.Num() * 22.f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), Canvas->ClipX - 262.f, Top, 240.f, Skills.Num() * 22.f + 12.f);
	for (int32 i = 0; i < Skills.Num(); ++i)
	{
		DrawText(Skills[i].Key, Skills[i].Value ? FLinearColor(0.85f, 0.7f, 1.f) : FLinearColor(0.55f, 0.55f, 0.55f),
			Canvas->ClipX - 250.f, Top + 8.f + i * 22.f, nullptr, 1.1f);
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
	const int32 Known = Naomi->GetSpells().FilterByPredicate([Naomi](const FigruliaSpell& Spell) { return Naomi->IsKnown(Spell); }).Num();
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), Left - 12.f, Line - 10.f, 330.f, Known * 38.f + 16.f);
	for (const FigruliaSpell& Spell : Naomi->GetSpells())
	{
		if (!Naomi->IsKnown(Spell))
		{
			continue;
		}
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

	if (!State->GetNotice().IsEmpty())
	{
		DrawCenteredText(State->GetNotice(), Canvas->ClipY * 0.6f, FLinearColor(0.75f, 0.4f, 1.f), 1.5f);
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
	const float Top = 150.f;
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

bool AigruliaHUD::DrawBoss()
{
	const APawn* Me = PlayerOwner->GetPawn();
	for (TActorIterator<AigruliaEnemy> It(GetWorld()); It; ++It)
	{
		const AigruliaMagister* Magister = Cast<AigruliaMagister>(*It);
		if (Magister && !Magister->GetLine().IsEmpty())
		{
			DrawCenteredText(Magister->GetLine(), Canvas->ClipY * 0.66f, FLinearColor(0.85f, 0.75f, 1.f), 1.4f);
		}
		const UAbilitySystemComponent* ASC = It->GetAbilitySystemComponent();
		const float Range = Magister ? 2600.f : 1600.f;
		if (It->IsDead() || It->GetData()->Title.IsEmpty() || !ASC || (Me && FVector::Dist2D(Me->GetActorLocation(), It->GetActorLocation()) > Range))
		{
			continue;
		}
		if (Me && GetWorld()->LineTraceTestByObjectType(Me->GetActorLocation() + FVector(0.f, 0.f, 60.f), It->GetActorLocation() + FVector(0.f, 0.f, 60.f), FCollisionObjectQueryParams(ECC_WorldStatic))
			&& !Magister)
		{
			continue; // ще за стіною
		}
		const float Fraction = ASC->GetNumericAttribute(UigruliaAttributeSet::GetHealthAttribute())
			/ FMath::Max(ASC->GetNumericAttribute(UigruliaAttributeSet::GetMaxHealthAttribute()), 1.f);
		const float Width = FMath::Min(760.f, Canvas->ClipX * 0.6f);
		const float Left = (Canvas->ClipX - Width) * 0.5f;
		const bool bExposed = !Magister || Magister->IsExposed();
		const FLinearColor Color = !bExposed ? FLinearColor(0.3f, 0.2f, 0.45f, 0.9f) : Magister && Magister->GetPlates() > 0 ? FLinearColor(0.45f, 0.45f, 0.5f, 0.9f) : FLinearColor(0.75f, 0.08f, 0.1f, 0.9f);
		DrawCenteredText(It->GetAffix() == EigruliaAffix::None ? It->GetData()->Title : It->GetData()->Title + TEXT("  -  ") + igruliaAffix::GetName(It->GetAffix()),
			24.f, FLinearColor(0.95f, 0.9f, 0.8f), 1.4f);
		DrawBar(Left, 54.f, Width, 16.f, Fraction, Color);
		if (Magister)
		{
			for (const float Mark : { AigruliaMagister::CollectorHealth, AigruliaMagister::DarknessHealth })
			{
				DrawRect(FLinearColor::White, Left + Width * Mark - 1.f, 52.f, 2.f, 20.f);
			}
			for (int32 i = 0; i < Magister->GetPlates(); ++i)
			{
				DrawRect(FLinearColor(0.7f, 0.7f, 0.75f), Left + i * 26.f, 78.f, 22.f, 10.f);
			}
			const FString Hint = Magister->GetStage() == EigruliaMagisterStage::Darkness ? (bExposed ? TEXT("He is in the light: strike!") : TEXT("Only the light can hurt him: bring the lantern or lure him in"))
				: Magister->GetPlates() > 0 ? TEXT("Knock the armour off him")
				: Magister->GetStage() == EigruliaMagisterStage::Collector && Magister->GetAttackPhase() == EigruliaAttackPhase::Special ? TEXT("He calls the armour: break the piles!") : TEXT("");
			DrawCenteredText(Hint, 76.f, bExposed ? FLinearColor(1.f, 0.85f, 0.3f) : FLinearColor(0.75f, 0.6f, 1.f), 1.15f);
		}
		const FString States = It->GetStatus()->Describe();
		if (!States.IsEmpty())
		{
			DrawText(States, FLinearColor(1.f, 0.8f, 0.4f), Left + Width + 10.f, 52.f);
		}
		return true;
	}
	return false;
}

void AigruliaHUD::DrawYard()
{
	const TActorIterator<AigruliaWaveDirector> It(GetWorld());
	if (!It)
	{
		return;
	}
	const FLinearColor Gold(1.f, 0.8f, 0.25f);
	const bool bHunt = It->GetGoal() == EigruliaGoal::KillElite;
	const bool bBoss = It->GetGoal() == EigruliaGoal::Boss;
	if (bBoss && It->GetState() != EigruliaYardState::Cleared && DrawBoss())
	{
		return;
	}
	const AigruliaLantern* Lantern = It->GetGoal() == EigruliaGoal::Carry ? It->GetLantern() : nullptr;
	const AigruliaCharacter* Me = Cast<AigruliaCharacter>(PlayerOwner->GetPawn());
	if (Lantern && It->GetState() != EigruliaYardState::Cleared && Me && (Me->IsCarrying() || Lantern->IsInReach(Me)))
	{
		DrawCenteredText(Me->IsCarrying() ? TEXT("E: put the lantern down to fight") : TEXT("E: take the lantern"), Canvas->ClipY * 0.74f, Gold, 1.3f);
	}
	FVector Goal = It->GetActorLocation();
	FString Text;
	switch (It->GetState())
	{
	case EigruliaYardState::Waiting:
		Text = bBoss ? (It->IsGateOpen() ? TEXT("The gate is open: enter the throne hall") : TEXT("Defeat the guard of the gate")) : Lantern ? TEXT("Find the lantern of the order") : bHunt ? TEXT("Something waits at the altar") : TEXT("Reach the circle and hold it");
		Goal = bBoss && !It->IsGateOpen() ? It->GetGuardLocation() : Lantern ? Lantern->GetActorLocation() : Goal;
		break;
	case EigruliaYardState::Holding:
		if (bBoss)
		{
			Text = TEXT("Return to the throne hall");
			break;
		}
		if (bHunt)
		{
			DrawCenteredText(FString::Printf(TEXT("KILL THE ELITE   wave %d"), It->GetWave()), 28.f, Gold, 1.3f);
			DrawBar(Canvas->ClipX * 0.5f - 200.f, 58.f, 400.f, 12.f, 1.f - It->GetProgress(), FLinearColor(0.7f, 0.1f, 0.8f));
			return;
		}
		if (Lantern)
		{
			Text = It->IsHeld() ? TEXT("CARRY THE LANTERN to the altar. Broken armour burns in its light") : TEXT("The lantern is on the floor: take it");
			Goal = It->IsHeld() ? Goal : Lantern->GetActorLocation();
			DrawBar(Canvas->ClipX * 0.5f - 200.f, 58.f, 400.f, 12.f, It->GetProgress(), Gold);
			break;
		}
		Text = FString::Printf(TEXT("HOLD THE POINT  %.0f%%   wave %d%s"), It->GetProgress() * 100.f, It->GetWave(), It->IsHeld() ? TEXT("") : TEXT("   - return to the circle!"));
		DrawBar(Canvas->ClipX * 0.5f - 200.f, 58.f, 400.f, 12.f, It->GetProgress(), It->IsHeld() ? Gold : FLinearColor(0.5f, 0.5f, 0.5f));
		break;
	case EigruliaYardState::Portal:
		Text = TEXT("The portal is open: gather there");
		Goal = It->GetPortalLocation();
		break;
	default:
		DrawCenteredText(It->HasNextMap() ? TEXT("THE PORTAL TAKES YOU") : TEXT("RUN COMPLETE"), Canvas->ClipY * 0.4f, Gold, 2.5f);
		return;
	}
	DrawCenteredText(Text, 28.f, Gold, 1.3f);

	const FVector Screen = Project(Goal + FVector(0.f, 0.f, 250.f), true);
	if (Screen.Z > 0.f && PlayerOwner->GetPawn() && (Lantern || !It->IsHeld()))
	{
		DrawText(FString::Printf(TEXT("V  %.0f m"), FVector::Dist(Goal, PlayerOwner->GetPawn()->GetActorLocation()) / 100.f), Gold, Screen.X - 20.f, Screen.Y, nullptr, 1.2f);
	}
}
