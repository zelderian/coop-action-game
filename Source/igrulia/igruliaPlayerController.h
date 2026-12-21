// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "igruliaEcho.h"
#include "igruliaPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;

/**
 *  Basic PlayerController class for a third person game
 *  Manages input mappings
 */
UCLASS(abstract)
class AigruliaPlayerController : public APlayerController
{
	GENERATED_BODY()
	
protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category ="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	virtual void Tick(float DeltaSeconds) override;

	/** Мертвий гравець дивиться очима напарника. Перевіряється постійно: напарник теж може померти або відродитися */
	void UpdateSpectateTarget();

	float SpectateTimer = 0.f;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

public:

	/** ТИМЧАСОВО: підняти всіх у нокауті й повернути мертвих (працює і без тіла, тому живе в контролері) */
	UFUNCTION(Exec)
	void ReviveAll();

	UFUNCTION(Server, Reliable)
	void Server_ReviveAll();

	/** Змінити героя: Hero Kael або Hero Naomi */
	UFUNCTION(Exec)
	void Hero(const FString& Name);

	UFUNCTION(Server, Reliable)
	void Server_SetHero(EigruliaHero NewHero);

	/** Сервер дізнається, які сили гравець поглинув раніше */
	UFUNCTION(Server, Reliable)
	void Server_LoadAbsorbed(uint8 Bits);

	/** ТИМЧАСОВО: забути поглинуті сили (і в профілі), щоб перевірити перше поглинання ще раз */
	UFUNCTION(Exec)
	void ForgetAbsorbed();

	/** ТИМЧАСОВО: заспавнити ворогів-мечників перед собою (SpawnEnemy 3) */
	UFUNCTION(Exec)
	void SpawnEnemy(int32 Count = 1);

	UFUNCTION(Server, Reliable)
	void Server_SpawnEnemy(int32 Count);

	/** ТИМЧАСОВО: шкода всім ворогам (HitEnemies 60 розбиває мечників до ядра; HitEnemies 20 Lightning: тип Fire, Frost або Lightning) */
	UFUNCTION(Exec)
	void HitEnemies(float Damage = 60.f, const FString& Type = TEXT(""));

	UFUNCTION(Server, Reliable)
	void Server_HitEnemies(float Damage, const FString& Type);

};
