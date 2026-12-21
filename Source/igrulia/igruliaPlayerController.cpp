// Copyright Epic Games, Inc. All Rights Reserved.


#include "igruliaPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Blueprint/UserWidget.h"
#include "igrulia.h"
#include "igruliaGameMode.h"
#include "igruliaGameState.h"
#include "igruliaCharacter.h"
#include "igruliaPlayerState.h"
#include "igruliaProfile.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Widgets/Input/SVirtualJoystick.h"

void AigruliaPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		Server_LoadAbsorbed(UigruliaProfile::LoadAbsorbed());
	}

	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(Logigrulia, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void AigruliaPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Вибір відлуння: 1, 2, 3 (працює і в нокауті, і після смерті)
	AigruliaPlayerState* State = IsLocalController() ? GetPlayerState<AigruliaPlayerState>() : nullptr;
	if (State && State->GetOffer().Num() > 0)
	{
		const FKey Keys[] = { EKeys::One, EKeys::Two, EKeys::Three };
		for (int32 i = 0; i < State->GetOffer().Num() && i < 3; ++i)
		{
			if (WasInputKeyJustPressed(Keys[i]))
			{
				State->Server_ChooseEcho(i);
				break;
			}
		}
	}

	// Забіг скінчився: хост починає новий
	const AigruliaGameState* Run = GetWorld()->GetGameState<AigruliaGameState>();
	if (HasAuthority() && IsLocalController() && Run && (Run->bRunLost || Run->bRunWon) && WasInputKeyJustPressed(EKeys::Enter))
	{
		if (AigruliaGameMode* GameMode = GetWorld()->GetAuthGameMode<AigruliaGameMode>())
		{
			GameMode->StartNewRun();
		}
	}

	// На клієнті теж: коли зникає тіло, рушій скидає камеру вже після команди сервера
	if (!GetPawn() && (HasAuthority() || IsLocalController()))
	{
		SpectateTimer -= DeltaSeconds;
		if (SpectateTimer <= 0.f)
		{
			SpectateTimer = 0.25f;
			UpdateSpectateTarget();
		}
	}
}

void AigruliaPlayerController::Server_LoadAbsorbed_Implementation(uint8 Bits)
{
	if (AigruliaPlayerState* State = GetPlayerState<AigruliaPlayerState>())
	{
		State->SetAbsorbed(Bits);
	}
}

void AigruliaPlayerController::ForgetAbsorbed()
{
	UigruliaProfile::SaveAbsorbed(0);
	Server_LoadAbsorbed(0);
}

void AigruliaPlayerController::UpdateSpectateTarget()
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (!GameState)
	{
		return;
	}

	// Поточного напарника не міняємо, поки він живий. Якщо живих немає, дивимось на того, хто в нокауті
	const AigruliaCharacter* Current = Cast<AigruliaCharacter>(GetViewTarget());
	if (Current && Current->IsAlive())
	{
		return;
	}
	AigruliaCharacter* Best = nullptr;
	for (const APlayerState* OtherState : GameState->PlayerArray)
	{
		AigruliaCharacter* Other = OtherState ? OtherState->GetPawn<AigruliaCharacter>() : nullptr;
		if (Other && Other->IsAlive())
		{
			Best = Other;
			break;
		}
		if (Other && Other->IsDowned() && !Best)
		{
			Best = Other;
		}
	}
	if (Best && Best != Current)
	{
		SetViewTarget(Best);
	}
}

void AigruliaPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
}

bool AigruliaPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void AigruliaPlayerController::ReviveAll()
{
	Server_ReviveAll();
}

void AigruliaPlayerController::Server_ReviveAll_Implementation()
{
	if (AigruliaGameMode* GameMode = GetWorld()->GetAuthGameMode<AigruliaGameMode>())
	{
		GameMode->DebugReviveAll();
	}
}

void AigruliaPlayerController::SpawnEnemy(int32 Count)
{
	Server_SpawnEnemy(Count);
}

void AigruliaPlayerController::Server_SpawnEnemy_Implementation(int32 Count)
{
	if (AigruliaGameMode* GameMode = GetWorld()->GetAuthGameMode<AigruliaGameMode>())
	{
		GameMode->DebugSpawnEnemies(GetPawn(), Count);
	}
}

void AigruliaPlayerController::HitEnemies(float Damage, const FString& Type)
{
	Server_HitEnemies(Damage, Type);
}

void AigruliaPlayerController::Server_HitEnemies_Implementation(float Damage, const FString& Type)
{
	if (AigruliaGameMode* GameMode = GetWorld()->GetAuthGameMode<AigruliaGameMode>())
	{
		GameMode->DebugHitEnemies(Damage, Type);
	}
}

void AigruliaPlayerController::Hero(const FString& Name)
{
	Server_SetHero(Name.StartsWith(TEXT("N")) ? EigruliaHero::Naomi : EigruliaHero::Kael);
}

void AigruliaPlayerController::Server_SetHero_Implementation(EigruliaHero NewHero)
{
	if (AigruliaPlayerState* State = GetPlayerState<AigruliaPlayerState>())
	{
		State->SetHero(NewHero);
	}
}
