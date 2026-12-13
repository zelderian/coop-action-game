// Copyright Epic Games, Inc. All Rights Reserved.


#include "igruliaPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Blueprint/UserWidget.h"
#include "igrulia.h"
#include "igruliaGameMode.h"
#include "Widgets/Input/SVirtualJoystick.h"

void AigruliaPlayerController::BeginPlay()
{
	Super::BeginPlay();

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
