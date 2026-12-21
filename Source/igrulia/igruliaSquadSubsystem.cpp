#include "igruliaSquadSubsystem.h"
#include "igrulia.h"
#include "igruliaCharacter.h"
#include "igruliaLantern.h"
#include "igruliaEnemy.h"
#include "igruliaEnemyData.h"
#include "Engine/World.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"

namespace
{
	// Числа підбираємо на тестах
	constexpr float ThinkInterval = 0.2f;
	constexpr float AlertRadius = 1500.f;		// тривога передається союзникам поруч
	constexpr float HelpSearchRadius = 3000.f;	// як далеко одинак шукає підмогу
	constexpr float EngageDistance = 1000.f;	// звідки можна отримати дозвіл на удар
	constexpr float IsolatedDistance = 1200.f;	// гравець далі від напарника вважається самотнім
	constexpr int32 MaxAttackers = 2;			// звичайний ліміт тих, хто б'є одного гравця
	constexpr int32 MaxOnslaught = 4;			// ліміт під час натиску
	constexpr int32 SurroundCount = 4;			// від скількох оточують
	constexpr float SignalDuration = 1.f;
	constexpr float RestDuration = 3.5f;
	constexpr float FeintChance = 0.25f;

	constexpr float PriestReviveRadius = 2000.f;	// далі праведник до ядра не піде
	constexpr float PriestFleeDistance = 650.f;	// ближче до гравця тікає
	constexpr float PriestBackDistance = 1150.f;	// де тримається за своїми

	constexpr float TogetherDistance = 700.f;	// ближче напарник вважається поруч

	constexpr float SameLevel = 130.f;			// різниця висот, яка ще вважається одним рівнем
	constexpr float ArcherTooClose = 450.f;		// ближче лучник відходить
	constexpr float ArcherMaxRange = 2000.f;
	constexpr float ArcherMaxSilence = 5.f;		// мовчить довше: стріляє звідти, де стоїть
	constexpr float ArcherMaxTravel = 6.f;		// не дійшов за цей час: шукає інше місце
	constexpr float ArcherPatience = 2.f;		// скільки чекає зручної миті, потім стріляє так

	float AngleAround(const FVector& Center, const FVector& Point)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(Point.Y - Center.Y, Point.X - Center.X));
	}

	FVector PointAround(const FVector& Center, float Angle, float Radius)
	{
		return Center + FRotator(0.f, Angle, 0.f).Vector() * Radius;
	}

	bool HasClearLine(const UWorld* World, const FVector& From, const FVector& To)
	{
		return !World->LineTraceTestByObjectType(From, To, FCollisionObjectQueryParams(ECC_WorldStatic));
	}

	/** Найближча точка навігації на потрібній висоті */
	bool ProjectToLevel(const UWorld* World, const FVector& Point, const FVector& Extent, FVector& Out)
	{
		const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		FNavLocation Result;
		if (Nav && Nav->ProjectPointToNavigation(Point, Result, Extent))
		{
			Out = Result.Location;
			return true;
		}
		return false;
	}

	/** Підлога під точкою, якщо вона є */
	bool FindFloor(const UWorld* World, const FVector& From, float Depth, FVector& Out)
	{
		FHitResult Hit;
		if (World->LineTraceSingleByObjectType(Hit, From, From - FVector(0.f, 0.f, Depth), FCollisionObjectQueryParams(ECC_WorldStatic))
			&& !Hit.bStartPenetrating && Hit.ImpactNormal.Z > 0.7f)
		{
			Out = Hit.ImpactPoint;
			return true;
		}
		return false;
	}
}

bool UigruliaSquadSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UigruliaSquadSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UigruliaSquadSubsystem, STATGROUP_Tickables);
}

void UigruliaSquadSubsystem::RegisterEnemy(AigruliaEnemy* Enemy)
{
	Enemies.AddUnique(Enemy);
}

void UigruliaSquadSubsystem::UnregisterEnemy(AigruliaEnemy* Enemy)
{
	Enemies.Remove(Enemy);
}

void UigruliaSquadSubsystem::Alert(AigruliaEnemy* Enemy)
{
	if (!Enemy)
	{
		return;
	}
	Enemy->SetAlerted();
	for (const TWeakObjectPtr<AigruliaEnemy>& Other : Enemies)
	{
		if (Other.IsValid() && FVector::Dist(Other->GetActorLocation(), Enemy->GetActorLocation()) <= AlertRadius)
		{
			Other->SetAlerted();
		}
	}
}

bool UigruliaSquadSubsystem::HasPriestNear(const AigruliaEnemy* Fallen) const
{
	for (const TWeakObjectPtr<AigruliaEnemy>& Weak : Enemies)
	{
		const AigruliaEnemy* Other = Weak.Get();
		if (Other && Other != Fallen && Other->IsPriest() && Other->CanFight()
			&& FVector::Dist(Other->GetActorLocation(), Fallen->GetActorLocation()) < PriestReviveRadius)
		{
			return true;
		}
	}
	return false;
}

bool UigruliaSquadSubsystem::IsBeingRevived(const AigruliaEnemy* Fallen) const
{
	for (const TWeakObjectPtr<AigruliaEnemy>& Weak : Enemies)
	{
		if (Weak.IsValid() && Weak->CanFight() && Weak->GetRitualTarget() == Fallen)
		{
			return true;
		}
	}
	return false;
}

void UigruliaSquadSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (GetWorld()->GetNetMode() == NM_Client)
	{
		return;
	}

	ThinkTimer += DeltaTime;
	if (ThinkTimer >= ThinkInterval)
	{
		Think(ThinkTimer);
		ThinkTimer = 0.f;
	}
}

void UigruliaSquadSubsystem::Think(float DeltaTime)
{
	Enemies.RemoveAll([](const TWeakObjectPtr<AigruliaEnemy>& Enemy) { return !Enemy.IsValid(); });
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	for (auto It = Guards.CreateIterator(); It; ++It)
	{
		It.Value().Timer -= ThinkInterval;
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = Perches.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	if (!GameState || Enemies.IsEmpty())
	{
		Squads.Reset();
		return;
	}

	// Спершу живі гравці. Якщо таких немає, добивають тих, хто в нокауті
	TArray<AigruliaCharacter*> Players;
	TArray<AigruliaCharacter*> Downed;
	TArray<AigruliaCharacter*> Veiled; // цих вороги не бачать
	for (const APlayerState* State : GameState->PlayerArray)
	{
		AigruliaCharacter* Player = State ? State->GetPawn<AigruliaCharacter>() : nullptr;
		if (Player && Player->IsAlive())
		{
			(Player->IsVeiled() ? Veiled : Players).Add(Player);
		}
		else if (Player && Player->IsDowned())
		{
			Downed.Add(Player);
		}
	}
	if (Players.IsEmpty() && Veiled.IsEmpty())
	{
		Players = Downed;
	}

	// Хто може битися і хто вже помітив гравців
	TArray<AigruliaEnemy*> Fighters;
	for (const TWeakObjectPtr<AigruliaEnemy>& Weak : Enemies)
	{
		AigruliaEnemy* Enemy = Weak.Get();
		if (!Enemy->CanFight())
		{
			continue;
		}
		if (!Enemy->IsAlerted())
		{
			for (const AigruliaCharacter* Player : Players)
			{
				if (FVector::Dist(Enemy->GetActorLocation(), Player->GetActorLocation()) <= Enemy->GetData()->SightRange
					&& HasClearLine(GetWorld(), Enemy->GetActorLocation(), Player->GetActorLocation()))
				{
					Alert(Enemy);
					break;
				}
			}
		}
		if (Enemy->IsAlerted() && !Players.IsEmpty())
		{
			Fighters.Add(Enemy);
		}
		else
		{
			Enemy->OrderIdle();
		}
	}

	// Розподіл цілей: тиск ділиться між гравцями
	TMap<AigruliaCharacter*, int32> Load;
	for (const AigruliaEnemy* Enemy : Fighters)
	{
		if (AigruliaCharacter* Current = Enemy->GetTarget())
		{
			Load.FindOrAdd(Current)++;
		}
	}
	TMap<AigruliaCharacter*, TArray<AigruliaEnemy*>> Groups;
	for (AigruliaEnemy* Enemy : Fighters)
	{
		AigruliaCharacter* Current = Enemy->GetTarget();
		if (!Enemy->IsBusy() || !Players.Contains(Current))
		{
			if (Current)
			{
				Load.FindOrAdd(Current)--;
			}
			AigruliaCharacter* Best = ChooseTarget(Enemy, Players, Load);
			Load.FindOrAdd(Best)++;
			Enemy->SetTarget(Best);
		}
		Groups.FindOrAdd(Enemy->GetTarget()).Add(Enemy);
	}

	for (auto It = Squads.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || !Groups.Contains(It.Key().Get()))
		{
			It.RemoveCurrent();
		}
	}
	for (TPair<AigruliaCharacter*, TArray<AigruliaEnemy*>>& Group : Groups)
	{
		UpdateSquad(Group.Key, Squads.FindOrAdd(Group.Key), Group.Value, DeltaTime);
	}
}

AigruliaCharacter* UigruliaSquadSubsystem::ChooseTarget(const AigruliaEnemy* Enemy, const TArray<AigruliaCharacter*>& Players,
	const TMap<AigruliaCharacter*, int32>& Load) const
{
	AigruliaCharacter* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();

	for (AigruliaCharacter* Player : Players)
	{
		// Менше = краще. Базово ближчий, але не всі на одного
		float Score = FVector::Dist(Enemy->GetActorLocation(), Player->GetActorLocation()) + 500.f * Load.FindRef(Player);
		if (Player == Enemy->GetTarget())
		{
			Score -= 300.f; // не смикатися між цілями
		}
		if (Player->IsReviving())
		{
			Score -= 500.f;
		}
		if (Player->IsCarrying())
		{
			Score -= 250.f;
		}

		float NearestAlly = TNumericLimits<float>::Max();
		for (const AigruliaCharacter* Other : Players)
		{
			if (Other != Player)
			{
				NearestAlly = FMath::Min(NearestAlly, static_cast<float>(FVector::Dist(Other->GetActorLocation(), Player->GetActorLocation())));
			}
		}
		if (Players.Num() > 1 && NearestAlly > IsolatedDistance)
		{
			Score -= 400.f;
		}

		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Player;
		}
	}
	return Best;
}

void UigruliaSquadSubsystem::UpdateSquad(AigruliaCharacter* Player, FigruliaSquad& Squad, TArray<AigruliaEnemy*>& Members, float DeltaTime)
{
	if (!Squad.bInitialized)
	{
		Squad.bInitialized = true;
		Squad.BaseAngle = AngleAround(Player->GetActorLocation(), Members[0]->GetActorLocation());
	}

	if (Members.Num() == 1 && !Members[0]->IsPriest() && !Members[0]->IsElite() && !Members[0]->IsBusy() && TryCallForHelp(Members[0]))
	{
		return;
	}

	TArray<AigruliaEnemy*> Archers;
	TArray<AigruliaEnemy*> Melee;
	TArray<AigruliaEnemy*> Priests;
	TArray<AigruliaEnemy*> Elites;
	for (AigruliaEnemy* Enemy : Members)
	{
		(Enemy->IsElite() ? Elites : Enemy->IsPriest() ? Priests : Enemy->IsRanged() ? Archers : Melee).Add(Enemy);
	}

	Squad.RitualPriest = nullptr;
	if (Priests.Num() > 0)
	{
		UpdatePriests(Player, Squad, Priests, Melee, DeltaTime);
	}

	// Асасин нападає під прикриттям загону, а не сам на сам
	Squad.bDuel = Elites.ContainsByPredicate([](const AigruliaEnemy* Elite) { return !Elite->IsShadow(); });
	UpdateTerrain(Player, Squad, Melee);
	if (Elites.Num() > 0)
	{
		UpdateElites(Player, Squad, Elites);
	}
	if (Melee.Num() > 0)
	{
		if (!Squad.bDuel)
		{
			UpdateAttacks(Player, Squad, Melee, Members.Num(), DeltaTime);
		}
		UpdatePositions(Player, Squad, Melee, DeltaTime);
	}
	if (Archers.Num() > 0)
	{
		UpdateArchers(Player, Squad, Archers, DeltaTime);
	}
}

void UigruliaSquadSubsystem::UpdateElites(AigruliaCharacter* Player, FigruliaSquad& Squad, TArray<AigruliaEnemy*>& Elites)
{
	// Еліта б'ється сам на сам. Якщо їх кілька, нападає одна, решта чекає
	const FVector Center = Player->GetActorLocation();
	const bool bSomeoneBusy = Elites.ContainsByPredicate([](const AigruliaEnemy* Elite) { return Elite->IsAttacking(); });
	for (AigruliaEnemy* Elite : Elites)
	{
		if (Elite->IsBusy() || Elite->IsLeaping())
		{
			continue;
		}
		if (!Elite->IsInLeash(Player->GetActorLocation()))
		{
			Elite->OrderHold(Elite->GetHome()); // далеко за гравцем не женеться
			continue;
		}
		if (Elite->IsShadow())
		{
			const float Wait = AllyDistance(Player) < TogetherDistance ? Elite->GetData()->TogetherDelay : 0.f;
			if (!bSomeoneBusy && Elite->IsCooldownReady(Wait) && !AigruliaLantern::IsLit(GetWorld(), Elite->GetActorLocation()))
			{
				Elite->BeginVanish();
				return;
			}
			const float Around = AngleAround(Center, Elite->GetActorLocation()) + Squad.SpinDirection * 30.f;
			Elite->OrderHold(PointAround(FVector(Center.X, Center.Y, Squad.GroundZ), Around, 750.f));
			continue;
		}
		if (!bSomeoneBusy && Elite->IsCooldownReady())
		{
			Elite->OrderAttack(0.f, false);
			return;
		}
		const float Angle = AngleAround(Center, Elite->GetActorLocation()) + Squad.SpinDirection * 25.f;
		Elite->OrderHold(PointAround(FVector(Center.X, Center.Y, Squad.GroundZ), Angle, 380.f));
	}
}

void UigruliaSquadSubsystem::UpdateTerrain(AigruliaCharacter* Player, FigruliaSquad& Squad, TArray<AigruliaEnemy*>& Members)
{
	// У польоті рівень не міняємо: гравець просто стрибнув
	if (Player->GetCharacterMovement()->IsMovingOnGround() || Squad.GroundZ == 0.f)
	{
		const FVector Feet = Player->GetNavAgentLocation();
		Squad.GroundZ = Feet.Z;

		int32 Free = 0;
		int32 Drops = 0;
		for (int32 i = 0; i < 12; ++i)
		{
			const FVector Point = PointAround(Feet, i * 30.f, 280.f);
			FVector Found;
			if (ProjectToLevel(GetWorld(), Point, FVector(40.f, 40.f, 90.f), Found))
			{
				++Free;
			}
			else if (!FindFloor(GetWorld(), Point + FVector(0.f, 0.f, 60.f), 210.f, Found)
				&& HasClearLine(GetWorld(), Feet + FVector(0.f, 0.f, 60.f), Point + FVector(0.f, 0.f, 60.f)))
			{
				++Drops; // обрив, а не стіна
			}
		}
		Squad.bElevated = Drops >= 3;
		Squad.Capacity = Squad.bElevated ? FMath::Clamp(Free / 3, 1, 3) : 99;
	}

	// Хто вже нагорі або ліз туди, той продовжує. Вільні місця займають найближчі
	const FVector Center(Player->GetActorLocation().X, Player->GetActorLocation().Y, Squad.GroundZ);
	const TArray<TWeakObjectPtr<AigruliaEnemy>> Previous = Squad.Climbers;
	Members.Sort([&](const AigruliaEnemy& A, const AigruliaEnemy& B)
	{
		auto Score = [&](const AigruliaEnemy& Enemy)
		{
			const FVector Feet = Enemy.GetNavAgentLocation();
			float Result = FVector::Dist(Feet, Center);
			if (FMath::Abs(Feet.Z - Squad.GroundZ) < SameLevel && Result < 600.f)
			{
				Result -= 5000.f;
			}
			if (Previous.Contains(&Enemy))
			{
				Result -= 400.f;
			}
			return Result;
		};
		return Score(A) < Score(B);
	});
	Squad.Climbers.Reset();
	for (int32 i = 0; i < FMath::Min(Members.Num(), Squad.Capacity); ++i)
	{
		Squad.Climbers.Add(Members[i]);
	}
}

bool UigruliaSquadSubsystem::FindPerch(const AigruliaEnemy* Archer, const AigruliaCharacter* Player, FVector& OutLocation) const
{
	const UWorld* World = GetWorld();
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	const ANavigationData* NavData = Nav ? Nav->GetDefaultNavDataInstance() : nullptr;
	if (!NavData)
	{
		return false;
	}

	const FVector Center = Player->GetActorLocation();
	TArray<TPair<float, FVector>> Options;
	for (const float Radius : { 650.f, 900.f, 1200.f, 1500.f, 1800.f })
	{
		const float Offset = FMath::FRandRange(0.f, 15.f);
		for (int32 i = 0; i < 24; ++i)
		{
			// Зверху вниз: перша підлога і є найвища точка в цьому місці
			FVector Floor;
			FVector Spot;
			if (!FindFloor(World, PointAround(Center, Offset + i * 15.f, Radius) + FVector(0.f, 0.f, 700.f), 1500.f, Floor)
				|| !ProjectToLevel(World, Floor, FVector(70.f, 70.f, 60.f), Spot)
				|| !HasClearLine(World, Spot + FVector(0.f, 0.f, 135.f), Center))
			{
				continue;
			}

			float Score = FMath::Clamp(Spot.Z - (Center.Z - 96.f), -200.f, 450.f) * 2.f;	// висота
			Score -= FVector::Dist(Spot, Archer->GetActorLocation()) * 0.3f;				// довго йти
			Score -= FMath::Abs(Radius - 1000.f) * 0.3f;
			Score += FMath::FRandRange(0.f, 120.f);
			if (FVector::Dist2D(Spot, Archer->GetActorLocation()) < 300.f)
			{
				Score -= 700.f; // нове місце шукають, бо старе вже не годиться
			}
			for (const TPair<TWeakObjectPtr<AigruliaEnemy>, FigruliaPerch>& Other : Perches)
			{
				if (Other.Value.bValid && Other.Key.Get() != Archer && FVector::Dist(Other.Value.Location, Spot) < 350.f)
				{
					Score -= 1500.f; // місце зайняте іншим лучником
				}
			}
			for (const TWeakObjectPtr<AigruliaEnemy>& Ally : Enemies)
			{
				if (Ally.IsValid() && Ally->HasShield() && Ally->CanFight()
					&& FMath::PointDistToSegment(Ally->GetActorLocation(), Center, Spot) < 250.f)
				{
					Score += 200.f; // за щитом
					break;
				}
			}
			Options.Emplace(Score, Spot);
		}
	}

	// Перевірка шляху дорога, тому лише для найкращих
	Options.Sort([](const TPair<float, FVector>& A, const TPair<float, FVector>& B) { return A.Key > B.Key; });
	for (int32 i = 0; i < FMath::Min(Options.Num(), 6); ++i)
	{
		FPathFindingQuery Query(Archer->GetController(), *NavData, Archer->GetNavAgentLocation(), Options[i].Value);
		Query.SetAllowPartialPaths(false);
		const FPathFindingResult Path = const_cast<UNavigationSystemV1*>(Nav)->FindPathSync(Query);
		if (Path.IsSuccessful() && !Path.IsPartial())
		{
			OutLocation = Options[i].Value;
			return true;
		}
	}
	return false;
}

float UigruliaSquadSubsystem::NearestPlayerDistance(const FVector& Point) const
{
	float Best = TNumericLimits<float>::Max();
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	for (const APlayerState* State : GameState->PlayerArray)
	{
		const AigruliaCharacter* Player = State ? State->GetPawn<AigruliaCharacter>() : nullptr;
		if (Player && Player->IsAlive())
		{
			Best = FMath::Min(Best, static_cast<float>(FVector::Dist(Player->GetActorLocation(), Point)));
		}
	}
	return Best;
}

float UigruliaSquadSubsystem::AllyDistance(const AigruliaCharacter* Player) const
{
	float Best = TNumericLimits<float>::Max();
	for (const APlayerState* State : GetWorld()->GetGameState()->PlayerArray)
	{
		const AigruliaCharacter* Other = State ? State->GetPawn<AigruliaCharacter>() : nullptr;
		if (Other && Other != Player && Other->IsAlive())
		{
			Best = FMath::Min(Best, static_cast<float>(FVector::Dist(Other->GetActorLocation(), Player->GetActorLocation())));
		}
	}
	return Best;
}

AigruliaCharacter* UigruliaSquadSubsystem::FindLoneliestPlayer() const
{
	AigruliaCharacter* Best = nullptr;
	float BestDist = -1.f;
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (!GameState)
	{
		return nullptr;
	}
	for (const APlayerState* State : GameState->PlayerArray)
	{
		AigruliaCharacter* Player = State ? State->GetPawn<AigruliaCharacter>() : nullptr;
		if (Player && Player->IsAlive() && !Player->IsVeiled())
		{
			// Удвох відстань однакова в обох: нічию розв'язує випадок
			const float Dist = FMath::Min(AllyDistance(Player), 1.e6f) + FMath::FRand();
			if (Dist > BestDist)
			{
				BestDist = Dist;
				Best = Player;
			}
		}
	}
	return Best;
}

AigruliaEnemy* UigruliaSquadSubsystem::FindCoreFor(const AigruliaEnemy* Priest) const
{
	AigruliaEnemy* Best = nullptr;
	float BestDist = PriestReviveRadius;
	for (const TWeakObjectPtr<AigruliaEnemy>& Weak : Enemies)
	{
		AigruliaEnemy* Core = Weak.Get();
		if (Core && Core->AwaitsPriest() && !IsBeingRevived(Core))
		{
			const float Dist = FVector::Dist(Core->GetActorLocation(), Priest->GetActorLocation());
			if (Dist < BestDist)
			{
				BestDist = Dist;
				Best = Core;
			}
		}
	}
	return Best;
}

bool UigruliaSquadSubsystem::FindBackSpot(const AigruliaEnemy* Priest, const AigruliaCharacter* Player,
	const TArray<AigruliaEnemy*>& Melee, FVector& OutLocation) const
{
	const FVector Center = Player->GetActorLocation();
	const FVector Feet = Player->GetNavAgentLocation();
	const FVector From = Priest->GetActorLocation();
	float BestScore = -TNumericLimits<float>::Max();

	for (int32 i = 0; i < 16; ++i)
	{
		FVector Spot;
		if (!ProjectToLevel(GetWorld(), PointAround(Feet, i * 22.5f, PriestBackDistance), FVector(120.f, 120.f, 400.f), Spot))
		{
			continue;
		}
		float Score = FMath::Min(NearestPlayerDistance(Spot), PriestBackDistance);	// подалі від усіх гравців
		Score -= FVector::Dist(From, Spot) * 0.35f;
		if (FMath::PointDistToSegment(Center, From, Spot) < 400.f)
		{
			Score -= 800.f; // не бігти повз гравця
		}
		if (HasClearLine(GetWorld(), Spot + FVector(0.f, 0.f, 135.f), Center))
		{
			Score += 250.f;
		}
		for (const AigruliaEnemy* Ally : Melee)
		{
			if (FMath::PointDistToSegment(Ally->GetActorLocation(), Center, Spot) < 250.f)
			{
				Score += Ally->HasShield() ? 350.f : 150.f; // за спинами своїх
			}
		}
		if (Score > BestScore)
		{
			BestScore = Score;
			OutLocation = Spot;
		}
	}
	return BestScore > -TNumericLimits<float>::Max();
}

void UigruliaSquadSubsystem::UpdatePriests(AigruliaCharacter* Player, FigruliaSquad& Squad, TArray<AigruliaEnemy*>& Priests,
	const TArray<AigruliaEnemy*>& Melee, float DeltaTime)
{
	const FVector Center = Player->GetActorLocation();
	for (AigruliaEnemy* Priest : Priests)
	{
		if (Priest->GetRitualTarget())
		{
			Squad.RitualPriest = Priest;
		}
		if (Priest->IsBusy() || Priest->IsLeaping())
		{
			continue;
		}

		const FVector Eyes = Priest->GetActorLocation() + FVector(0.f, 0.f, 40.f);
		const float Danger = NearestPlayerDistance(Priest->GetActorLocation());

		// 1. Є кого підняти: підходить на відстань ритуалу
		AigruliaEnemy* Core = Priest->IsRitualReady() && Danger > 300.f ? FindCoreFor(Priest) : nullptr;
		if (Core)
		{
			if (FVector::Dist(Priest->GetActorLocation(), Core->GetActorLocation()) < Priest->GetData()->RitualRange
				&& HasClearLine(GetWorld(), Eyes, Core->GetActorLocation()))
			{
				Priest->BeginRitual(Core);
				Squad.RitualPriest = Priest;
			}
			else
			{
				Priest->OrderRetreat(Core->GetNavAgentLocation());
			}
			continue;
		}

		// 2. Тримається позаду, від гравця тікає
		FigruliaPerch& Spot = Perches.FindOrAdd(Priest);
		Spot.Timer -= DeltaTime;
		const bool bFlee = Danger < PriestFleeDistance;
		const bool bStale = !Spot.bValid || Spot.Timer <= 0.f || NearestPlayerDistance(Spot.Location) < PriestFleeDistance;
		if (bStale && (Spot.Timer <= 0.f || bFlee))
		{
			Spot.bValid = FindBackSpot(Priest, Player, Melee, Spot.Location);
			Spot.Timer = bFlee ? 1.f : 3.f;
		}

		// 3. Темний снаряд, коли гравець на відстані
		const float Dist = FVector::Dist(Priest->GetActorLocation(), Center);
		if (!bFlee && Dist < ArcherMaxRange && Priest->IsCooldownReady() && HasClearLine(GetWorld(), Eyes, Center))
		{
			Priest->OrderShoot(0.f);
			continue;
		}
		if (Spot.bValid)
		{
			if (bFlee)
			{
				Priest->OrderRetreat(Spot.Location);
			}
			else
			{
				Priest->OrderHold(Spot.Location);
			}
		}
	}
}

void UigruliaSquadSubsystem::UpdateArchers(AigruliaCharacter* Player, FigruliaSquad& Squad, TArray<AigruliaEnemy*>& Archers, float DeltaTime)
{
	const FVector Center = Player->GetActorLocation();
	Squad.ShotTimer -= DeltaTime;

	TArray<AigruliaEnemy*> Ready;
	for (AigruliaEnemy* Archer : Archers)
	{
		const bool bSees = HasClearLine(GetWorld(), Archer->GetActorLocation() + FVector(0.f, 0.f, 40.f), Center);
		const float Dist = FVector::Dist(Archer->GetActorLocation(), Center);
		FigruliaPerch& Perch = Perches.FindOrAdd(Archer);
		Perch.Timer -= DeltaTime;
		Perch.Silent += DeltaTime;
		Perch.Blind = bSees ? 0.f : Perch.Blind + DeltaTime;

		// Нова позиція: вистрілявся, не бачить ціль, не може дійти, гравець упритул або задалеко
		const bool bArrived = Perch.bValid && FVector::Dist(Archer->GetNavAgentLocation(), Perch.Location) < 150.f;
		Perch.Travel = bArrived ? 0.f : Perch.Travel + DeltaTime;
		const bool bNeedsMove = !Perch.bValid || Perch.Travel > ArcherMaxTravel || Dist > ArcherMaxRange * 0.95f
			|| Perch.Blind > ArcherMaxTravel || Archer->GetShotsFired() >= Archer->GetData()->ShotsPerPosition
			|| (bArrived && !bSees) || (bArrived && Dist < ArcherTooClose);
		if (bNeedsMove && Perch.Timer <= 0.f && !Archer->IsBusy() && !Archer->IsLeaping())
		{
			Perch.Timer = 1.5f;
			Perch.bValid = false;
			Perch.Travel = 0.f;
			Perch.Blind = 0.f;
			FVector Spot;
			if (FindPerch(Archer, Player, Spot))
			{
				Perches[Archer].Location = Spot;
				Perches[Archer].bValid = true;
				Archer->ResetShots();
			}
		}

		const FigruliaPerch& Current = Perches[Archer];
		if (!Archer->IsBusy())
		{
			if (Current.bValid)
			{
				Archer->OrderHold(Current.Location);
			}
			else if (!bSees || Dist > ArcherMaxRange)
			{
				Archer->OrderHold(Center); // доброго місця немає: іде шукати гравця
			}
			if (!Squad.bDuel && bSees && Dist < ArcherMaxRange && Dist > 250.f && Archer->IsCooldownReady() && !Archer->IsLeaping()
				&& (!Current.bValid || Current.Silent > ArcherMaxSilence || FVector::Dist(Archer->GetNavAgentLocation(), Current.Location) < 150.f))
			{
				Ready.Add(Archer);
			}
		}
	}

	// Першим стріляє той, хто мовчить найдовше
	Ready.Sort([this](const AigruliaEnemy& A, const AigruliaEnemy& B)
	{
		return Perches.FindRef(const_cast<AigruliaEnemy*>(&A)).Silent > Perches.FindRef(const_cast<AigruliaEnemy*>(&B)).Silent;
	});

	// Натиск: залп разом з усіма
	if (Squad.bVolley && Ready.Num() > 0)
	{
		Squad.bVolley = false;
		for (int32 i = 0; i < Ready.Num(); ++i)
		{
			Ready[i]->OrderShoot(i * 0.15f);
			Perches[Ready[i]].Silent = 0.f;
		}
		Squad.ShotTimer = 3.f;
		return;
	}
	Squad.bVolley = false;

	// Звичайний постріл: ловить мить, коли гравець б'є, летить чи піднімає напарника
	if (Ready.Num() > 0 && Squad.ShotTimer <= 0.f && (Player->IsVulnerableMoment() || Squad.ShotTimer < -ArcherPatience))
	{
		Ready[0]->OrderShoot(0.f);
		Perches[Ready[0]].Silent = 0.f;
		Squad.ShotTimer = FMath::FRandRange(1.8f, 2.8f);
	}
}

void UigruliaSquadSubsystem::UpdateAttacks(AigruliaCharacter* Player, FigruliaSquad& Squad, TArray<AigruliaEnemy*>& Members, int32 SquadSize, float DeltaTime)
{
	const FVector Center = Player->GetActorLocation();
	const bool bLarge = SquadSize >= SurroundCount && Members.Num() >= 2 && Squad.Capacity >= 3;

	int32 Attackers = 0;
	TArray<AigruliaEnemy*> Ready;
	for (AigruliaEnemy* Enemy : Members)
	{
		if (Enemy->IsAttacking())
		{
			++Attackers;
		}
		else if (!Enemy->IsBusy() && Squad.Climbers.Contains(Enemy) && FVector::Dist(Enemy->GetActorLocation(), Center) <= EngageDistance)
		{
			Ready.Add(Enemy);
		}
	}

	Squad.GrantTimer -= DeltaTime;
	Squad.RestTimer -= DeltaTime;

	// Натиск закінчився: вікно для гравця
	if (Squad.bOnslaught)
	{
		if (Attackers > 0)
		{
			return;
		}
		Squad.bOnslaught = false;
		Squad.RestTimer = RestDuration;
		Squad.OnslaughtTimer = FMath::FRandRange(10.f, 14.f);
	}

	// Сигнал пролунав: 3-4 вороги з різних боків ідуть разом
	if (Squad.bSignal)
	{
		Squad.SignalTimer -= DeltaTime;
		if (Squad.SignalTimer > 0.f)
		{
			return;
		}
		Squad.bSignal = false;

		TArray<AigruliaEnemy*> Pool;
		for (AigruliaEnemy* Enemy : Members)
		{
			if (!Enemy->IsAttacking() && Squad.Climbers.Contains(Enemy) && FVector::Dist(Enemy->GetActorLocation(), Center) <= EngageDistance)
			{
				Pool.Add(Enemy);
			}
		}
		Pool.Sort([Center](const AigruliaEnemy& A, const AigruliaEnemy& B)
		{
			return AngleAround(Center, A.GetActorLocation()) < AngleAround(Center, B.GetActorLocation());
		});
		const int32 Count = FMath::Min(Pool.Num(), SquadSize > SurroundCount ? MaxOnslaught : 3);
		for (int32 i = 0; i < Count; ++i)
		{
			Pool[i * Pool.Num() / Count]->OrderAttack(i * 0.25f, false);
		}
		Squad.bOnslaught = Count > 0;
		Squad.bVolley = true;
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] squad ONSLAUGHT: %d of %d attack %s"), Count, Members.Num(), *Player->GetName());
		return;
	}

	if (bLarge && Squad.RestTimer <= 0.f)
	{
		Squad.OnslaughtTimer -= DeltaTime;
		if (Squad.OnslaughtTimer <= 0.f)
		{
			// Чекаємо, поки закінчаться поточні удари, потім сигнал
			if (Attackers == 0 && Ready.Num() >= FMath::Min(3, Members.Num()))
			{
				Squad.bSignal = true;
				Squad.SignalTimer = SignalDuration;
				for (AigruliaEnemy* Enemy : Ready)
				{
					Enemy->BeginSignal(SignalDuration);
				}
				UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] squad SIGNAL (%d members)"), Members.Num());
			}
			return;
		}
	}

	if (Squad.RestTimer > 0.f || Squad.GrantTimer > 0.f || Attackers >= FMath::Min3(MaxAttackers, Members.Num(), Squad.Capacity))
	{
		return;
	}

	// Звичайний дозвіл: ближчий, з перевагою тому, хто збоку або за спиною
	const FVector Facing = FRotator(0.f, Player->GetBaseAimRotation().Yaw, 0.f).Vector();
	AigruliaEnemy* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (AigruliaEnemy* Enemy : Ready)
	{
		if (!Enemy->IsCooldownReady())
		{
			continue;
		}
		const FVector ToEnemy = Enemy->GetActorLocation() - Center;
		float Score = ToEnemy.Size2D() + FMath::FRandRange(0.f, 150.f);
		if (FVector::DotProduct(Facing, ToEnemy.GetSafeNormal2D()) < 0.f)
		{
			Score -= 150.f;
		}
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Enemy;
		}
	}
	if (!Best)
	{
		return;
	}

	// Обман має сенс, лише коли є кому вдарити замість нього
	const bool bFeint = Ready.Num() >= 2 && FMath::FRand() < FeintChance;
	Best->OrderAttack(0.f, bFeint);
	if (Members.Num() == 1)
	{
		Squad.GrantTimer = FMath::FRandRange(1.5f, 2.5f); // одинак обережний
	}
	else
	{
		Squad.GrantTimer = bFeint ? 0.3f : FMath::FRandRange(0.7f, 1.3f);
	}
}

void UigruliaSquadSubsystem::UpdatePositions(AigruliaCharacter* Player, FigruliaSquad& Squad, TArray<AigruliaEnemy*>& Members, float DeltaTime)
{
	const FVector Center = Player->GetActorLocation();
	const int32 Num = Members.Num();

	Squad.SpinTimer -= DeltaTime;
	if (Squad.SpinTimer <= 0.f)
	{
		Squad.SpinTimer = FMath::FRandRange(5.f, 9.f);
		Squad.SpinDirection = -Squad.SpinDirection;
	}

	// Кути місць навколо гравця
	TArray<float> Slots;
	float Radius = 400.f;
	if (Num == 1)
	{
		// Сам на сам: кружляє на безпечній відстані
		Slots.Add(AngleAround(Center, Members[0]->GetActorLocation()) + Squad.SpinDirection * 25.f);
	}
	else if (Num < SurroundCount)
	{
		// Кліщі: один перед очима, решта заходить збоку і ззаду.
		// Фронт повертається повільніше за камеру, щоб вороги не бігали колами
		const float Facing = Player->GetBaseAimRotation().Yaw;
		const float Delta = FMath::FindDeltaAngleDegrees(Squad.BaseAngle, Facing);
		Squad.BaseAngle += FMath::Clamp(Delta, -60.f * DeltaTime, 60.f * DeltaTime);
		Slots = { Squad.BaseAngle, Squad.BaseAngle + 130.f };
		if (Num == 3)
		{
			Slots.Add(Squad.BaseAngle - 130.f);
		}
		Radius = 350.f;
	}
	else
	{
		// Оточення: рівномірно по колу, яке повільно обертається
		Squad.BaseAngle += Squad.SpinDirection * 12.f * DeltaTime;
		for (int32 i = 0; i < Num; ++i)
		{
			Slots.Add(Squad.BaseAngle + 360.f * i / Num);
		}
	}

	if (Squad.bDuel)
	{
		Radius = 800.f; // коло навколо двобою з елітою
	}

	// Місця роздаємо за порядком по колу, щоб вороги не перетинали шлях один одному
	auto Normalize = [](float Angle) { return FRotator::ClampAxis(Angle); };
	Members.Sort([&](const AigruliaEnemy& A, const AigruliaEnemy& B)
	{
		return Normalize(AngleAround(Center, A.GetActorLocation())) < Normalize(AngleAround(Center, B.GetActorLocation()));
	});
	for (float& Slot : Slots)
	{
		Slot = Normalize(Slot);
	}
	Slots.Sort();

	int32 BestShift = 0;
	float BestCost = TNumericLimits<float>::Max();
	for (int32 Shift = 0; Shift < Num; ++Shift)
	{
		float Cost = 0.f;
		for (int32 i = 0; i < Num; ++i)
		{
			Cost += FMath::Abs(FMath::FindDeltaAngleDegrees(AngleAround(Center, Members[i]->GetActorLocation()), Slots[(i + Shift) % Num]));
		}
		if (Cost < BestCost)
		{
			BestCost = Cost;
			BestShift = Shift;
		}
	}

	// Щит стає перед гравцем, решта по боках
	const float Facing = Squad.RitualPriest.IsValid() ? AngleAround(Center, Squad.RitualPriest->GetActorLocation()) : Player->GetBaseAimRotation().Yaw;
	auto OffFront = [&](int32 i) { return FMath::Abs(FMath::FindDeltaAngleDegrees(Facing, Slots[(i + BestShift) % Num])); };
	int32 Front = 0;
	int32 Shield = INDEX_NONE;
	for (int32 i = 0; i < Num; ++i)
	{
		Front = OffFront(i) < OffFront(Front) ? i : Front;
		if (Members[i]->HasShield() && (Shield == INDEX_NONE || OffFront(i) < OffFront(Shield)))
		{
			Shield = i;
		}
	}
	if (Shield != INDEX_NONE && Num > 1)
	{
		Members.Swap(Shield, Front);
	}

	for (int32 i = 0; i < Num; ++i)
	{
		if (!Members[i]->IsBusy())
		{
			const float SlotAngle = Slots[(i + BestShift) % Num];
			const FVector Level(Center.X, Center.Y, Squad.GroundZ);
			FVector Spot;
			if (Squad.bElevated)
			{
				if (Squad.Climbers.Contains(Members[i]))
				{
					// Лізе до гравця на його рівень
					Members[i]->OrderHold(ProjectToLevel(GetWorld(), PointAround(Level, SlotAngle, 220.f), FVector(120.f, 120.f, 80.f), Spot) ? Spot : Level);
				}
				// Вартовий тримає місце кілька секунд, щоб не стрибати туди-сюди
				else if (const FigruliaPerch* Guard = Guards.Find(Members[i]); Guard && Guard->Timer > 0.f
					&& FVector::Dist2D(Guard->Location, Level) < 800.f && FVector::Dist2D(Guard->Location, Level) > 300.f)
				{
					Members[i]->OrderHold(Guard->Location);
				}
				else if (FindFloor(GetWorld(), PointAround(Level, SlotAngle, 520.f) + FVector(0.f, 0.f, 60.f), 2000.f, Spot)
					&& ProjectToLevel(GetWorld(), Spot, FVector(150.f, 150.f, 80.f), Spot))
				{
					// Решта тримає підступи внизу і перекриває виходи
					FigruliaPerch& NewGuard = Guards.FindOrAdd(Members[i]);
					NewGuard.Location = Spot;
					NewGuard.Timer = FMath::FRandRange(4.f, 7.f);
					Members[i]->OrderHold(Spot);
				}
				continue;
			}

			// Великий загін стоїть у два кільця
			const float SlotRadius = (Num > 6 && i % 2 == 1) ? Radius + 220.f : Radius;
			Members[i]->OrderHold(PointAround(Level, SlotAngle, SlotRadius));
		}
	}
}

bool UigruliaSquadSubsystem::TryCallForHelp(AigruliaEnemy* Enemy)
{
	AigruliaEnemy* Nearest = nullptr;
	float NearestDist = HelpSearchRadius;
	for (const TWeakObjectPtr<AigruliaEnemy>& Weak : Enemies)
	{
		AigruliaEnemy* Other = Weak.Get();
		if (Other && Other != Enemy && Other->CanFight() && !Other->IsAlerted())
		{
			const float Dist = FVector::Dist(Other->GetActorLocation(), Enemy->GetActorLocation());
			if (Dist < NearestDist)
			{
				NearestDist = Dist;
				Nearest = Other;
			}
		}
	}
	if (!Nearest)
	{
		return false;
	}

	if (NearestDist < 500.f)
	{
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s brings help"), *Enemy->GetName());
		Alert(Nearest);
		return false;
	}
	Enemy->OrderRetreat(Nearest->GetActorLocation());
	return true;
}
