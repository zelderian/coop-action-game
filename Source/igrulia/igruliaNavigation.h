// Навігація з висотою: сітка сама будує місця стрибків між рівнями, а вороги їх перестрибують

#pragma once

#include "CoreMinimal.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavAreas/NavArea.h"
#include "BaseGeneratedNavLinksProxy.h"
#include "igruliaNavigation.generated.h"

/** Стрибок дорожчий за ходьбу: якщо поруч є рампа, ворог вибере її */
UCLASS()
class UigruliaNavArea_Jump : public UNavArea
{
	GENERATED_BODY()

public:
	UigruliaNavArea_Jump();
};

/** Ворог дійшов до місця стрибка: запускаємо його по дузі */
UCLASS()
class UigruliaNavLinkProxy : public UBaseGeneratedNavLinksProxy
{
	GENERATED_BODY()

public:
	virtual bool OnLinkMoveStarted(UObject* PathComp, const FVector& DestPoint) override;
};

UCLASS()
class AigruliaNavMesh : public ARecastNavMesh
{
	GENERATED_BODY()

public:
	AigruliaNavMesh(const FObjectInitializer& ObjectInitializer);
};
