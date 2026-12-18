#include "igruliaNavigation.h"
#include "igruliaEnemy.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"

UigruliaNavArea_Jump::UigruliaNavArea_Jump()
{
	DefaultCost = 1.5f;
	FixedAreaEnteringCost = 300.f;
	DrawColor = FColor::Cyan;
}

bool UigruliaNavLinkProxy::OnLinkMoveStarted(UObject* PathComp, const FVector& DestPoint)
{
	UPathFollowingComponent* Path = Cast<UPathFollowingComponent>(PathComp);
	const AAIController* AI = Path ? Cast<AAIController>(Path->GetOwner()) : nullptr;
	AigruliaEnemy* Enemy = AI ? Cast<AigruliaEnemy>(AI->GetPawn()) : nullptr;
	if (!Enemy)
	{
		return false;
	}
	Enemy->LeapTo(DestPoint, this);
	return true;
}

AigruliaNavMesh::AigruliaNavMesh(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	RuntimeGeneration = ERuntimeGenerationType::Dynamic;
	bGenerateNavLinks = true;

	NavLinkJumpConfigs.Reset();

	// Рушій шукає землю лише на глибині JumpMaxDepth ± допуск, тому для різних висот потрібні окремі записи.
	// Дуга має бути довгою і високою, інакше вона зачіпає край платформи і ланка відкидається
	auto AddJump = [this](const TCHAR* Name, float Length, float Depth, float Height, float Tolerance)
	{
		FNavLinkGenerationJumpConfig& Config = NavLinkJumpConfigs.AddDefaulted_GetRef();
		Config.Name = Name;
		Config.JumpLength = Length;
		Config.JumpDistanceFromEdge = 10.f;
		Config.JumpMaxDepth = Depth;
		Config.JumpHeight = Height;
		Config.JumpEndsHeightTolerance = Tolerance;
	};

	// Вгору і вниз через край платформи, разом від 40 до 600 см
	AddJump(TEXT("Ledge_1"), 200.f, 120.f, 140.f, 80.f);
	AddJump(TEXT("Ledge_2"), 200.f, 260.f, 140.f, 80.f);
	AddJump(TEXT("Ledge_3"), 200.f, 400.f, 140.f, 80.f);
	AddJump(TEXT("Ledge_4"), 200.f, 530.f, 140.f, 80.f);

	// Через прірву між платформами приблизно однієї висоти
	AddJump(TEXT("Gap_1"), 360.f, 0.f, 100.f, 120.f);
	AddJump(TEXT("Gap_2"), 500.f, 0.f, 120.f, 120.f);

	for (FNavLinkGenerationJumpConfig& Config : NavLinkJumpConfigs)
	{
		Config.UpDirectionAreaClass = UigruliaNavArea_Jump::StaticClass();
		Config.DownDirectionAreaClass = UigruliaNavArea_Jump::StaticClass();
		Config.LinkProxyClass = UigruliaNavLinkProxy::StaticClass();
		Config.FilterDistanceThreshold = 120.f;
	}
}
