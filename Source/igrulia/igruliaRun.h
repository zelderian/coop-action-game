// Забіг: те, що живе довше за одну карту (тільки сервер). Стан самих гравців переносить PlayerState

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "igruliaRun.generated.h"

class UigruliaEnemyData;

UCLASS()
class UigruliaRunSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Новий забіг: відлуння й рани не переносяться, рівень і досвід лишаються */
	void BeginNewRun();

	/** Перехід на наступну карту того самого забігу */
	void ContinueRun() { bNewRun = false; }
	bool IsNewRun() const { return bNewRun; }

	/** Випадкова еліта, якої в цьому забігу ще не було */
	UigruliaEnemyData* ChooseElite(const TArray<TObjectPtr<UigruliaEnemyData>>& Elites);

private:
	bool bNewRun = false;
	TSet<FName> ElitesMet;
};
