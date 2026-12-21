#include "igruliaRun.h"
#include "igruliaEnemyData.h"

void UigruliaRunSubsystem::BeginNewRun()
{
	bNewRun = true;
	ElitesMet.Reset();
}

UigruliaEnemyData* UigruliaRunSubsystem::ChooseElite(const TArray<TObjectPtr<UigruliaEnemyData>>& Elites)
{
	TArray<UigruliaEnemyData*> Fresh;
	TArray<UigruliaEnemyData*> All;
	for (UigruliaEnemyData* Elite : Elites)
	{
		if (Elite)
		{
			All.Add(Elite);
			if (!ElitesMet.Contains(Elite->GetFName()))
			{
				Fresh.Add(Elite);
			}
		}
	}
	const TArray<UigruliaEnemyData*>& From = Fresh.IsEmpty() ? All : Fresh;
	if (From.IsEmpty())
	{
		return nullptr;
	}
	UigruliaEnemyData* Pick = From[FMath::RandHelper(From.Num())];
	ElitesMet.Add(Pick->GetFName());
	return Pick;
}
