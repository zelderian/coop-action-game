#include "igruliaGameState.h"
#include "Net/UnrealNetwork.h"

void AigruliaGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AigruliaGameState, bRunLost);
	DOREPLIFETIME(AigruliaGameState, bRunWon);
}
