// GameState: спільний для всіх стан забігу

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "igruliaGameState.generated.h"

UCLASS()
class AigruliaGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Уся команда в нокауті або мертва. Поки лише напис, екрани поразки у Фазі 4 (4.7) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Run")
	bool bRunLost = false;

	/** Останню карту забігу пройдено */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Run")
	bool bRunWon = false;
};
