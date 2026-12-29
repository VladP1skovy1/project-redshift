// AI brain for beasts: perception + state machine

#include "Beasts/AI/BeastAIController.h"
#include "Beasts/BeastCharacter.h"
#include "Beasts/World/BeastRoamArea.h"
#include "Beasts/World/BeastPatrolRoute.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/DamageType.h"
#include "Components/CapsuleComponent.h"
#include "Variant_Shooter/ShooterCharacter.h"

static TAutoConsoleVariable<bool> CVarBeastsDebug(
	TEXT("Beasts.Debug"),
	false,
	TEXT("Draw beast AI debug info (state, sight radius, home, movement goal)"),
	ECVF_Cheat);

static TAutoConsoleVariable<bool> CVarBeastsDebugShowHome(
	TEXT("Beasts.Debug.ShowHome"),
	true,
	TEXT("Draw the home point and wander radius when Beasts.Debug is on"),
	ECVF_Cheat);

static TAutoConsoleVariable<bool> CVarBeastsDebugShowLastKnown(
	TEXT("Beasts.Debug.ShowLastKnown"),
	true,
	TEXT("Draw the last known player position when Beasts.Debug is on"),
	ECVF_Cheat);

ABeastAIController::ABeastAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;

	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	SightConfig->SightRadius = 1500.0f;
	SightConfig->LoseSightRadius = 2000.0f;
	SightConfig->PeripheralVisionAngleDegrees = 70.0f;
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = true;
	SightConfig->SetMaxAge(5.0f);

	BeastPerception = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Perception"));
	BeastPerception->ConfigureSense(*SightConfig);
	BeastPerception->SetDominantSense(SightConfig->GetSenseImplementation());
	SetPerceptionComponent(*BeastPerception);
}

void ABeastAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	Beast = Cast<ABeastCharacter>(InPawn);
	if (!Beast)
	{
		return;
	}

	ApplyPerceptionSettings();
	BeastPerception->OnTargetPerceptionUpdated.AddUniqueDynamic(this, &ABeastAIController::HandleTargetPerceptionUpdated);

	// start a moment later (pawn BeginPlay may not have run yet) and desync beasts from each other
	State = EBeastAIState::Idle;
	GetWorldTimerManager().SetTimer(IdleTimer, this, &ABeastAIController::StartIdleBehavior, FMath::FRandRange(0.2f, 1.0f), false);
}

void ABeastAIController::OnUnPossess()
{
	GetWorldTimerManager().ClearTimer(IdleTimer);
	GetWorldTimerManager().ClearTimer(AttackHitTimer);
	GetWorldTimerManager().ClearTimer(AttackEndTimer);
	bAttacking = false;
	StopMovement();
	State = EBeastAIState::Dead;
	Beast = nullptr;

	Super::OnUnPossess();
}

void ABeastAIController::ApplyPerceptionSettings()
{
	const float HalfHeight = Beast->GetCapsuleComponent() ? Beast->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	const float HeightMargin = HalfHeight * 2.0f + 200.0f;
	const float LoseRadius = FMath::Max(Beast->LoseSightRadius, Beast->SightRadius);
	SightConfig->SightRadius = FMath::Sqrt(FMath::Square(Beast->SightRadius) + FMath::Square(HeightMargin));
	SightConfig->LoseSightRadius = FMath::Sqrt(FMath::Square(LoseRadius) + FMath::Square(HeightMargin));
	SightConfig->PeripheralVisionAngleDegrees = 180.0f;
	BeastPerception->ConfigureSense(*SightConfig);
	BeastPerception->RequestStimuliListenerUpdate();
}

// ---------------------------------------------------------------------------
// State machine
// ---------------------------------------------------------------------------

void ABeastAIController::SetState(EBeastAIState NewState)
{
	if (State == NewState)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(IdleTimer);
	bIdleWaiting = false;
	State = NewState;
}

void ABeastAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!Beast || Beast->IsDead())
	{
		return;
	}

	EvaluateSight();

	if (State == EBeastAIState::Idle && IsHerdFollower())
	{
		UpdateHerdFollow();
	}
	else if (State == EBeastAIState::Idle && GetEffectiveIdleMovement() == EBeastIdleMovement::Stationary)
	{
		UpdateStationaryFacing(DeltaSeconds);
	}

	if (State == EBeastAIState::Flee)
	{
		UpdateFlee();
	}

	if (State == EBeastAIState::Chase || State == EBeastAIState::Attack)
	{
		UpdateChase(DeltaSeconds);
	}

	// aggressive beast that calmed down but still sees the player: attack again (after a short pause)
	if ((State == EBeastAIState::Idle || State == EBeastAIState::Return)
		&& Beast->Temperament == EBeastTemperament::Aggressive
		&& bTargetVisible && IsTargetAlive(Target.Get())
		&& GetWorld()->GetTimeSeconds() >= ReaggroAllowedTime)
	{
		StartChase(Target.Get(), false);
	}

#if ENABLE_DRAW_DEBUG
	if (CVarBeastsDebug.GetValueOnGameThread())
	{
		DrawDebug();
	}
#endif
}

void ABeastAIController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	Super::OnMoveCompleted(RequestID, Result);

	// replaced by a new move or stopped on purpose: the new owner of the movement handles it
	if (Result.IsInterrupted())
	{
		return;
	}

	bHasMoveGoal = false;

	if (!Beast)
	{
		return;
	}

	switch (State)
	{
	case EBeastAIState::Idle:
		// herd followers are driven by UpdateHerdFollow
		if (IsHerdFollower())
		{
			break;
		}

		// reached the point (or could not): rest a bit and pick the next one
		if (GetEffectiveIdleMovement() == EBeastIdleMovement::PatrolRoute)
		{
			WaitThenContinueIdle(Beast->PatrolRoute->WaitTimeMin, Beast->PatrolRoute->WaitTimeMax);
		}
		else if (GetEffectiveIdleMovement() != EBeastIdleMovement::Stationary)
		{
			const bool bFailed = !Result.IsSuccess();
			WaitThenContinueIdle(bFailed ? 0.5f : Beast->WanderWaitMin, bFailed ? 1.0f : Beast->WanderWaitMax);
		}
		break;

	case EBeastAIState::Return:
		SetState(EBeastAIState::Idle);
		StartIdleBehavior();
		break;

	case EBeastAIState::Chase:
		// arrived at the last known spot / lost the path: UpdateChase decides what next
		bMovingToActor = false;
		break;

	case EBeastAIState::Flee:
		// reached the flee point: keep running if the player is still close, otherwise wait to calm down
		if (IsThreatTooClose() || !Result.IsSuccess())
		{
			FleeFurther();
		}
		break;

	default:
		break;
	}
}

bool ABeastAIController::MoveToPoint(const FVector& Location, float AcceptanceRadius)
{
	const EPathFollowingRequestResult::Type Request = MoveToLocation(Location, AcceptanceRadius, true, true, true, false);

	bHasMoveGoal = Request == EPathFollowingRequestResult::RequestSuccessful;
	MoveGoal = Location;

	return Request != EPathFollowingRequestResult::Failed;
}

// ---------------------------------------------------------------------------
// Idle
// ---------------------------------------------------------------------------

EBeastIdleMovement ABeastAIController::GetEffectiveIdleMovement() const
{
	if (!Beast)
	{
		return EBeastIdleMovement::Stationary;
	}

	// missing area / route: fall back to wandering around home
	switch (Beast->IdleMovement)
	{
	case EBeastIdleMovement::WanderInArea:
		return Beast->RoamArea ? EBeastIdleMovement::WanderInArea : EBeastIdleMovement::WanderAroundHome;

	case EBeastIdleMovement::PatrolRoute:
		return Beast->PatrolRoute && Beast->PatrolRoute->GetNumPoints() > 0 ? EBeastIdleMovement::PatrolRoute : EBeastIdleMovement::WanderAroundHome;

	default:
		return Beast->IdleMovement;
	}
}

void ABeastAIController::StartIdleBehavior()
{
	if (!Beast || Beast->IsDead())
	{
		return;
	}

	SetState(EBeastAIState::Idle);
	Beast->SetRunning(false);

	// herd followers just stay around their leader
	if (IsHerdFollower())
	{
		PickHerdSpot();
		NextHerdUpdateTime = 0.0f;
		return;
	}

	// start the patrol from the closest point
	if (GetEffectiveIdleMovement() == EBeastIdleMovement::PatrolRoute)
	{
		PatrolIndex = Beast->PatrolRoute->FindClosestPoint(Beast->GetActorLocation()) - 1;
		PatrolDirection = 1;
	}

	ContinueIdle();
}

void ABeastAIController::WaitThenContinueIdle(float MinTime, float MaxTime)
{
	bIdleWaiting = true;
	const float Delay = FMath::Max(0.05f, FMath::FRandRange(MinTime, FMath::Max(MinTime, MaxTime)));
	GetWorldTimerManager().SetTimer(IdleTimer, this, &ABeastAIController::ContinueIdle, Delay, false);
}

void ABeastAIController::ContinueIdle()
{
	bIdleWaiting = false;

	if (!Beast || State != EBeastAIState::Idle)
	{
		return;
	}

	switch (GetEffectiveIdleMovement())
	{
	case EBeastIdleMovement::Stationary:
		// walk back to the spawn point if pushed away, otherwise just stand
		if (FVector::Dist2D(Beast->GetActorLocation(), Beast->GetHomeLocation()) > 100.0f)
		{
			MoveToPoint(Beast->GetHomeLocation(), 30.0f);
		}
		break;

	case EBeastIdleMovement::WanderAroundHome:
	case EBeastIdleMovement::WanderInArea:
		{
			FVector Point;
			if (PickWanderPoint(Point) && MoveToPoint(Point))
			{
				break;
			}

			// no valid point (no nav mesh?): try again later
			WaitThenContinueIdle(1.0f, 2.0f);
		}
		break;

	case EBeastIdleMovement::PatrolRoute:
		MoveToNextPatrolPoint();
		break;
	}
}

bool ABeastAIController::PickWanderPoint(FVector& OutLocation) const
{
	if (GetEffectiveIdleMovement() == EBeastIdleMovement::WanderInArea)
	{
		return Beast->RoamArea->GetRandomPoint(OutLocation);
	}

	const UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!NavSys)
	{
		return false;
	}

	FNavLocation NavLocation;
	if (NavSys->GetRandomReachablePointInRadius(Beast->GetHomeLocation(), Beast->WanderRadius, NavLocation))
	{
		OutLocation = NavLocation.Location;
		return true;
	}

	return false;
}

void ABeastAIController::MoveToNextPatrolPoint()
{
	ABeastPatrolRoute* Route = Beast->PatrolRoute;

	PatrolIndex = PatrolIndex < 0 ? 0 : Route->GetNextIndex(PatrolIndex, PatrolDirection);

	if (!MoveToPoint(Route->GetPoint(PatrolIndex)))
	{
		WaitThenContinueIdle(1.0f, 2.0f);
	}
}

void ABeastAIController::UpdateStationaryFacing(float DeltaSeconds)
{
	// standing at home: slowly turn back to the placed rotation
	if (bHasMoveGoal || Beast->GetVelocity().SizeSquared2D() > 25.0f)
	{
		return;
	}

	const FRotator Current = Beast->GetActorRotation();
	const FRotator Wanted(Current.Pitch, Beast->GetHomeRotation().Yaw, Current.Roll);
	if (!Current.Equals(Wanted, 1.0f))
	{
		Beast->SetActorRotation(FMath::RInterpConstantTo(Current, Wanted, DeltaSeconds, Beast->TurnRate * 0.5f));
	}
}

// ---------------------------------------------------------------------------
// Returning
// ---------------------------------------------------------------------------

void ABeastAIController::ReturnToIdle()
{
	if (!Beast || Beast->IsDead())
	{
		return;
	}

	// stop running wherever we were going
	StopMovement();
	bHasMoveGoal = false;

	// herd followers find their leader instead of walking home
	if (IsHerdFollower())
	{
		StartIdleBehavior();
		return;
	}

	FVector Point;
	if (GetReturnPoint(Point))
	{
		SetState(EBeastAIState::Return);
		Beast->SetRunning(false);
		if (MoveToPoint(Point, 80.0f))
		{
			return;
		}
	}

	// already in its zone (or no way back): just continue the idle behavior
	StartIdleBehavior();
}

bool ABeastAIController::GetReturnPoint(FVector& OutLocation)
{
	const FVector Location = Beast->GetActorLocation();

	switch (GetEffectiveIdleMovement())
	{
	case EBeastIdleMovement::Stationary:
		OutLocation = Beast->GetHomeLocation();
		return FVector::Dist2D(Location, OutLocation) > 100.0f;

	case EBeastIdleMovement::WanderAroundHome:
		OutLocation = Beast->GetHomeLocation();
		return FVector::Dist2D(Location, OutLocation) > Beast->WanderRadius;

	case EBeastIdleMovement::WanderInArea:
		return !Beast->RoamArea->ContainsLocation(Location) && Beast->RoamArea->GetRandomPoint(OutLocation);

	case EBeastIdleMovement::PatrolRoute:
		{
			const int32 Closest = Beast->PatrolRoute->FindClosestPoint(Location);
			OutLocation = Beast->PatrolRoute->GetPoint(Closest);
			return FVector::Dist2D(Location, OutLocation) > 150.0f;
		}
	}

	return false;
}

// ---------------------------------------------------------------------------
// Herd
// ---------------------------------------------------------------------------

bool ABeastAIController::IsHerdFollower() const
{
	return Beast && Beast->GetValidHerdLeader() != nullptr;
}

void ABeastAIController::PickHerdSpot()
{
	// a random spot around the leader, but not right in front of it
	const float Angle = FMath::FRandRange(70.0f, 290.0f);
	const float Distance = FMath::FRandRange(Beast->HerdMinDistance, FMath::Max(Beast->HerdMinDistance, Beast->HerdSpread));
	HerdSpotOffset = FVector(1.0f, 0.0f, 0.0f).RotateAngleAxis(Angle, FVector::UpVector) * Distance;

	NextHerdShuffleTime = GetWorld()->GetTimeSeconds()
		+ FMath::FRandRange(Beast->HerdShuffleTimeMin, FMath::Max(Beast->HerdShuffleTimeMin, Beast->HerdShuffleTimeMax));
}

void ABeastAIController::UpdateHerdFollow()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextHerdUpdateTime)
	{
		return;
	}
	NextHerdUpdateTime = Now + 0.4f;

	ABeastCharacter* Leader = Beast->GetValidHerdLeader();
	if (!Leader)
	{
		return;
	}

	// the leader is fighting or fleeing: wait where we are
	const ABeastAIController* LeaderAI = Cast<ABeastAIController>(Leader->GetController());
	if (LeaderAI && LeaderAI->GetState() != EBeastAIState::Idle && LeaderAI->GetState() != EBeastAIState::Return)
	{
		if (bHasMoveGoal)
		{
			StopMovement();
			bHasMoveGoal = false;
		}
		return;
	}

	// shuffle around from time to time, like a grazing herd
	if (Now >= NextHerdShuffleTime)
	{
		PickHerdSpot();
	}

	// our spot moves and turns together with the leader
	const FRotator LeaderYaw(0.0f, Leader->GetActorRotation().Yaw, 0.0f);
	FVector Spot = Leader->GetActorLocation() + LeaderYaw.RotateVector(HerdSpotOffset);

	if (const UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation NavLocation;
		if (NavSys->ProjectPointToNavigation(Spot, NavLocation, FVector(200.0f, 200.0f, 500.0f)))
		{
			Spot = NavLocation.Location;
		}
		else
		{
			// spot is off the nav mesh (wall, water): stay close to the leader instead
			Spot = Leader->GetActorLocation();
		}
	}

	const float DistanceToSpot = FVector::Dist2D(Beast->GetActorLocation(), Spot);

	if (DistanceToSpot < 120.0f)
	{
		return;
	}

	// fallen far behind: run, otherwise walk with the herd
	Beast->SetRunning(DistanceToSpot > Beast->HerdCatchUpDistance);

	if (!bHasMoveGoal || FVector::Dist2D(MoveGoal, Spot) > 100.0f)
	{
		MoveToPoint(Spot, 60.0f);
	}
}

// ---------------------------------------------------------------------------
// Fleeing
// ---------------------------------------------------------------------------

void ABeastAIController::HandleBeastDamaged(AActor* Attacker)
{
	if (!Beast || Beast->IsDead())
	{
		return;
	}

	// remember who hit us even if we could not see them
	if (APawn* AttackerPawn = Cast<APawn>(Attacker); AttackerPawn && AttackerPawn->IsPlayerControlled())
	{
		Target = Attacker;
		LastKnownTargetLocation = Attacker->GetActorLocation();
	}

	if (const ABeastCharacter* Leader = Beast->GetValidHerdLeader(); Leader && Leader->HerdReaction == EBeastHerdReaction::LeaderDefends)
	{
		StartFlee(Attacker);
		RaiseHerdAlarm(Attacker);
		return;
	}

	switch (Beast->Temperament)
	{
	case EBeastTemperament::Skittish:
	case EBeastTemperament::Passive:
		StartFlee(Attacker);
		break;

	case EBeastTemperament::Defensive:
	case EBeastTemperament::Aggressive:
		{
			const float Now = GetWorld()->GetTimeSeconds();
			LastProvokeTime = Now;
			LastSeenTime = Now; // being hit counts as knowing where the attacker is

			if (State != EBeastAIState::Chase && State != EBeastAIState::Attack)
			{
				StartChase(Attacker ? Attacker : Target.Get(), false);
			}
		}
		break;
	}

	RaiseHerdAlarm(Attacker);
}

void ABeastAIController::RaiseHerdAlarm(AActor* Attacker)
{
	if (!Attacker || !Beast)
	{
		return;
	}

	ABeastCharacter* Leader = Beast->GetValidHerdLeader();
	if (!Leader)
	{
		Leader = Beast;
	}

	if (Leader->HerdReaction != EBeastHerdReaction::LeaderDefends)
	{
		return;
	}

	for (TActorIterator<ABeastCharacter> It(GetWorld()); It; ++It)
	{
		ABeastCharacter* Member = *It;
		if (Member == Beast || Member->IsDead() || Member->GetValidHerdLeader() != Leader)
		{
			continue;
		}

		if (ABeastAIController* MemberAI = Cast<ABeastAIController>(Member->GetController()))
		{
			MemberAI->StartFlee(Attacker);
		}
	}

	if (Leader != Beast && !Leader->IsDead())
	{
		if (ABeastAIController* LeaderAI = Cast<ABeastAIController>(Leader->GetController()))
		{
			LeaderAI->DefendHerd(Attacker);
		}
	}
}

void ABeastAIController::DefendHerd(AActor* Attacker)
{
	if (!Beast || Beast->IsDead() || !Attacker)
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	Target = Attacker;
	LastKnownTargetLocation = Attacker->GetActorLocation();
	LastProvokeTime = Now;
	LastSeenTime = Now;

	if (State != EBeastAIState::Chase && State != EBeastAIState::Attack)
	{
		StartChase(Attacker, Beast->bNoticeBeforeChase);
	}
}

void ABeastAIController::StartFlee(AActor* From)
{
	if (!Beast || Beast->IsDead())
	{
		return;
	}

	if (From)
	{
		Threat = From;
		LastThreatLocation = From->GetActorLocation();
	}
	else if (!Threat.IsValid())
	{
		// unknown attacker: just run forward
		LastThreatLocation = Beast->GetActorLocation() - Beast->GetActorForwardVector() * 100.0f;
	}

	LastScareTime = GetWorld()->GetTimeSeconds();

	// already running: only pick a new direction if the threat is close
	if (State == EBeastAIState::Flee)
	{
		if (IsThreatTooClose())
		{
			FleeFurther();
		}
		return;
	}

	SetState(EBeastAIState::Flee);
	Beast->SetRunning(true);
	FleeFurther();
}

FVector ABeastAIController::GetThreatLocation() const
{
	return Threat.IsValid() ? Threat->GetActorLocation() : LastThreatLocation;
}

bool ABeastAIController::IsThreatTooClose() const
{
	return FVector::Dist2D(Beast->GetActorLocation(), GetThreatLocation()) < Beast->FleeSafeDistance;
}

void ABeastAIController::FleeFurther()
{
	LastThreatLocation = GetThreatLocation();
	NextFleeRepickTime = GetWorld()->GetTimeSeconds() + 0.75f;

	FVector Point;
	if (PickFleePoint(LastThreatLocation, Point) && MoveToPoint(Point, 50.0f))
	{
		return;
	}

	// cornered: stay put, try again shortly (UpdateFlee)
	StopMovement();
	bHasMoveGoal = false;
}

void ABeastAIController::UpdateFlee()
{
	const float Now = GetWorld()->GetTimeSeconds();

	// skittish beasts stay scared while they can see the player
	if (Beast->Temperament == EBeastTemperament::Skittish && bTargetVisible)
	{
		LastScareTime = Now;
	}

	// calmed down: walk back home
	if (Now - LastScareTime > Beast->FleeCalmDownTime && !IsThreatTooClose())
	{
		ReturnToIdle();
		return;
	}

	// re-check the direction from time to time: the player may cut us off
	if (Now >= NextFleeRepickTime)
	{
		const FVector ThreatNow = GetThreatLocation();
		const bool bThreatMoved = FVector::Dist2D(ThreatNow, LastThreatLocation) > 300.0f;
		const bool bGoalTowardsThreat = bHasMoveGoal
			&& FVector::Dist2D(MoveGoal, ThreatNow) < FVector::Dist2D(Beast->GetActorLocation(), ThreatNow);

		if (IsThreatTooClose() && (!bHasMoveGoal || bThreatMoved || bGoalTowardsThreat))
		{
			FleeFurther();
		}
		else
		{
			NextFleeRepickTime = Now + 0.75f;
		}
	}
}

bool ABeastAIController::PickFleePoint(const FVector& ThreatLocation, FVector& OutLocation) const
{
	const UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!NavSys)
	{
		return false;
	}

	const FVector Location = Beast->GetActorLocation();
	FVector Away = (Location - ThreatLocation).GetSafeNormal2D();
	if (Away.IsNearlyZero())
	{
		Away = -Beast->GetActorForwardVector();
	}

	// straight away first, then gradually wider angles (walls, cliffs...)
	static const float Angles[] = { 0.0f, 25.0f, -25.0f, 50.0f, -50.0f, 80.0f, -80.0f, 115.0f, -115.0f };

	for (const float Angle : Angles)
	{
		const FVector Direction = Away.RotateAngleAxis(Angle + FMath::FRandRange(-10.0f, 10.0f), FVector::UpVector);
		const FVector Candidate = Location + Direction * Beast->FleeDistance;

		FNavLocation NavLocation;
		if (!NavSys->ProjectPointToNavigation(Candidate, NavLocation, FVector(300.0f, 300.0f, 500.0f)))
		{
			continue;
		}

		// must actually take us further from the threat, and be reachable
		if (FVector::Dist2D(NavLocation.Location, ThreatLocation) <= FVector::Dist2D(Location, ThreatLocation) + 200.0f)
		{
			continue;
		}

		const UNavigationPath* Path = NavSys->FindPathToLocationSynchronously(GetWorld(), Location, NavLocation.Location, Beast);
		if (Path && Path->IsValid() && !Path->IsPartial())
		{
			OutLocation = NavLocation.Location;
			return true;
		}
	}

	// fallback: the reachable random point that is furthest from the threat
	float BestDistance = FVector::Dist2D(Location, ThreatLocation);
	bool bFound = false;

	for (int32 Attempt = 0; Attempt < 8; ++Attempt)
	{
		FNavLocation NavLocation;
		if (NavSys->GetRandomReachablePointInRadius(Location, Beast->FleeDistance, NavLocation))
		{
			const float Distance = FVector::Dist2D(NavLocation.Location, ThreatLocation);
			if (Distance > BestDistance + 100.0f)
			{
				BestDistance = Distance;
				OutLocation = NavLocation.Location;
				bFound = true;
			}
		}
	}

	return bFound;
}

// ---------------------------------------------------------------------------
// Chasing and attacking
// ---------------------------------------------------------------------------

bool ABeastAIController::IsTargetAlive(const AActor* Actor)
{
	if (!IsValid(Actor))
	{
		return false;
	}

	if (const AShooterCharacter* Player = Cast<AShooterCharacter>(Actor))
	{
		return !Player->IsDead();
	}

	return !Actor->ActorHasTag(FName("Dead"));
}

void ABeastAIController::StartChase(AActor* NewTarget, bool bPlayNotice)
{
	if (!Beast || Beast->IsDead() || !IsTargetAlive(NewTarget))
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();

	Target = NewTarget;
	LastKnownTargetLocation = NewTarget->GetActorLocation();
	LastProvokeTime = Now;

	SetState(EBeastAIState::Chase);
	Beast->SetRunning(true);
	bMovingToActor = false;
	NoticeEndTime = 0.0f;

	// roar first, then run
	if (bPlayNotice)
	{
		StopMovement();
		bHasMoveGoal = false;
		const float NoticeTime = Beast->PlayBeastAnimation(EBeastAnimSlot::Notice);
		NoticeEndTime = Now + (NoticeTime > 0.0f ? FMath::Min(NoticeTime, 3.0f) : 0.3f);
	}
}

float ABeastAIController::GetBodyDistance(const AActor* Actor) const
{
	float Distance = FVector::Dist2D(Beast->GetActorLocation(), Actor->GetActorLocation());
	Distance -= Beast->GetCapsuleComponent()->GetScaledCapsuleRadius();

	if (const ACharacter* OtherCharacter = Cast<ACharacter>(Actor))
	{
		Distance -= OtherCharacter->GetCapsuleComponent()->GetScaledCapsuleRadius();
	}

	return FMath::Max(0.0f, Distance);
}

bool ABeastAIController::IsFacing(const AActor* Actor, float MaxAngle) const
{
	const FVector ToActor = (Actor->GetActorLocation() - Beast->GetActorLocation()).GetSafeNormal2D();
	const float CosAngle = FVector::DotProduct(Beast->GetActorForwardVector().GetSafeNormal2D(), ToActor);
	return CosAngle >= FMath::Cos(FMath::DegreesToRadians(MaxAngle));
}

void ABeastAIController::FaceActor(const AActor* Actor, float DeltaSeconds)
{
	const FVector ToActor = Actor->GetActorLocation() - Beast->GetActorLocation();
	if (ToActor.SizeSquared2D() < 1.0f)
	{
		return;
	}

	const FRotator Current = Beast->GetActorRotation();
	const FRotator Wanted(Current.Pitch, ToActor.Rotation().Yaw, Current.Roll);
	Beast->SetActorRotation(FMath::RInterpConstantTo(Current, Wanted, DeltaSeconds, Beast->TurnRate));
}

bool ABeastAIController::ShouldGiveUpChase() const
{
	const float Now = GetWorld()->GetTimeSeconds();

	if (Beast->Temperament == EBeastTemperament::Defensive)
	{
		if (Beast->DefensiveGiveUpTime > 0.0f && Now - LastProvokeTime > Beast->DefensiveGiveUpTime)
		{
			return true;
		}

		if (Beast->DefensiveMaxDistanceFromHome > 0.0f
			&& FVector::Dist2D(Beast->GetActorLocation(), Beast->GetHomeLocation()) > Beast->DefensiveMaxDistanceFromHome)
		{
			return true;
		}

		return false;
	}

	if (Beast->Temperament == EBeastTemperament::Aggressive)
	{
		if (Beast->AggressiveGiveUpMode == EBeastGiveUpMode::LostSightForTime)
		{
			return !bTargetVisible && Now - LastSeenTime > Beast->LoseSightGiveUpTime;
		}

		const AActor* Current = Target.Get();
		return Current && FVector::Dist2D(Beast->GetActorLocation(), Current->GetActorLocation()) > Beast->GiveUpRadius;
	}

	// skittish / passive beasts never chase
	return true;
}

void ABeastAIController::UpdateChase(float DeltaSeconds)
{
	AActor* Current = Target.Get();

	if (!IsTargetAlive(Current) || ShouldGiveUpChase())
	{
		GiveUpChase();
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();

	// roaring or swinging: just keep turning to the player
	if (Now < NoticeEndTime || bAttacking)
	{
		FaceActor(Current, DeltaSeconds);
		return;
	}

	// a defensive beast knows who hit it; an aggressive one only knows what it sees
	const bool bKnowsWhere = bTargetVisible || Beast->Temperament == EBeastTemperament::Defensive || Now - LastSeenTime < 0.5f;
	if (bKnowsWhere)
	{
		LastKnownTargetLocation = Current->GetActorLocation();
	}

	// close enough: stop, turn, hit
	const bool bSameHeight = IsWithinVerticalReach(Current);
	if (bKnowsWhere && bSameHeight && GetBodyDistance(Current) <= Beast->AttackRange)
	{
		if (bHasMoveGoal || bMovingToActor)
		{
			StopMovement();
			bHasMoveGoal = false;
			bMovingToActor = false;
		}

		FaceActor(Current, DeltaSeconds);

		if (Now >= NextAttackTime && IsFacing(Current, Beast->AttackFacingAngle))
		{
			StartAttack();
		}
		return;
	}

	// run after the player, or to where it was last seen
	if (bKnowsWhere)
	{
		if (!bMovingToActor)
		{
			const EPathFollowingRequestResult::Type Result = MoveToActor(Current, FMath::Max(10.0f, Beast->AttackRange * 0.5f), true, true, false);
			bMovingToActor = Result == EPathFollowingRequestResult::RequestSuccessful;
			bHasMoveGoal = bMovingToActor;
		}
		MoveGoal = Current->GetActorLocation();
	}
	else if (bMovingToActor || (!bHasMoveGoal && FVector::Dist2D(Beast->GetActorLocation(), LastKnownTargetLocation) > 100.0f))
	{
		bMovingToActor = false;
		MoveToPoint(LastKnownTargetLocation, 50.0f);
	}
}

void ABeastAIController::StartAttack()
{
	const float Now = GetWorld()->GetTimeSeconds();

	bAttacking = true;
	NextAttackTime = Now + Beast->AttackCooldown;
	SetState(EBeastAIState::Attack);

	const float AnimTime = Beast->PlayBeastAnimation(EBeastAnimSlot::Attack);

	// damage lands after the wind-up; the beast is locked in place until the swing is over
	const float HitDelay = FMath::Max(0.01f, Beast->AttackHitDelay);
	const float LockTime = FMath::Clamp(AnimTime > 0.0f ? AnimTime : HitDelay + 0.25f, HitDelay + 0.1f, Beast->AttackCooldown);

	GetWorldTimerManager().SetTimer(AttackHitTimer, this, &ABeastAIController::PerformAttackHit, HitDelay, false);
	GetWorldTimerManager().SetTimer(AttackEndTimer, this, &ABeastAIController::FinishAttack, LockTime, false);
}

void ABeastAIController::PerformAttackHit()
{
	AActor* Victim = Target.Get();
	if (!Beast || Beast->IsDead() || !IsTargetAlive(Victim))
	{
		return;
	}

	// the player can step out of reach or to the side during the wind-up
	const bool bInReach = GetBodyDistance(Victim) <= Beast->AttackRange * 1.3f
		&& IsFacing(Victim, Beast->AttackFacingAngle + 30.0f)
		&& IsWithinVerticalReach(Victim);

	if (!bInReach)
	{
		return;
	}

	TSubclassOf<UDamageType> DamageType = Beast->AttackDamageType ? Beast->AttackDamageType : TSubclassOf<UDamageType>(UDamageType::StaticClass());
	UGameplayStatics::ApplyDamage(Victim, Beast->AttackDamage, this, Beast, DamageType);
	Beast->NotifyAttackHit(Victim);
}

void ABeastAIController::FinishAttack()
{
	bAttacking = false;

	if (Beast && !Beast->IsDead())
	{
		Beast->StopBeastOneShot();
	}

	if (State == EBeastAIState::Attack)
	{
		SetState(EBeastAIState::Chase);
	}
}

void ABeastAIController::GiveUpChase()
{
	GetWorldTimerManager().ClearTimer(AttackHitTimer);
	GetWorldTimerManager().ClearTimer(AttackEndTimer);

	if (bAttacking && Beast)
	{
		Beast->StopBeastOneShot();
	}

	bAttacking = false;
	bMovingToActor = false;
	NoticeEndTime = 0.0f;

	// don't re-attack the very next frame if the player is still in view
	ReaggroAllowedTime = GetWorld()->GetTimeSeconds() + 3.0f;

	ReturnToIdle();
}

// ---------------------------------------------------------------------------
// Perception
// ---------------------------------------------------------------------------

void ABeastAIController::HandleTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
	if (!Beast || Beast->IsDead())
	{
		return;
	}

	// only the player matters (not other beasts, props, etc.)
	const APawn* SeenPawn = Cast<APawn>(Actor);
	if (!SeenPawn || !SeenPawn->IsPlayerControlled())
	{
		return;
	}

	if (Stimulus.WasSuccessfullySensed())
	{
		PerceivedActor = Actor;
		bPerceivedByEngine = true;
	}
	else if (PerceivedActor.Get() == Actor)
	{
		bPerceivedByEngine = false;
	}

	EvaluateSight();
}

bool ABeastAIController::IsInsideVision(const AActor* Actor, float Radius) const
{
	if (!Actor || !Beast)
	{
		return false;
	}

	const FVector ToActor = Actor->GetActorLocation() - Beast->GetActorLocation();
	if (ToActor.Size2D() > Radius)
	{
		return false;
	}

	const float SenseRadius = Beast->GetCapsuleComponent()->GetScaledCapsuleRadius() + Beast->AttackRange + 100.0f;
	if (Beast->VisionHalfAngle >= 180.0f || ToActor.Size2D() <= SenseRadius)
	{
		return true;
	}

	const FVector Forward = Beast->GetActorForwardVector().GetSafeNormal2D();
	const float CosAngle = FVector::DotProduct(Forward, ToActor.GetSafeNormal2D());
	return CosAngle >= FMath::Cos(FMath::DegreesToRadians(Beast->VisionHalfAngle));
}

bool ABeastAIController::IsWithinVerticalReach(const AActor* Actor) const
{
	if (!Actor || !Beast)
	{
		return false;
	}

	float Reach = Beast->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 100.0f;
	if (const ACharacter* OtherCharacter = Cast<ACharacter>(Actor))
	{
		Reach += OtherCharacter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}

	return FMath::Abs(Actor->GetActorLocation().Z - Beast->GetActorLocation().Z) < Reach;
}

void ABeastAIController::EvaluateSight()
{
	if (!Beast || Beast->IsDead())
	{
		return;
	}

	AActor* Actor = PerceivedActor.Get();
	const bool bKeeping = bTargetVisible && Target.Get() == Actor;
	const float Radius = bKeeping ? FMath::Max(Beast->LoseSightRadius, Beast->SightRadius) : Beast->SightRadius;
	const bool bVisibleNow = bPerceivedByEngine && Actor && IsInsideVision(Actor, Radius);

	if (bVisibleNow)
	{
		const bool bNewlySpotted = !bKeeping;

		Target = Actor;
		bTargetVisible = true;
		LastKnownTargetLocation = Actor->GetActorLocation();
		LastSeenTime = GetWorld()->GetTimeSeconds();

		if (bNewlySpotted)
		{
			OnTargetSpotted(Actor);
		}
	}
	else if (bTargetVisible && Target.IsValid())
	{
		AActor* LostActor = Target.Get();
		bTargetVisible = false;
		LastKnownTargetLocation = LostActor->GetActorLocation();
		LastSeenTime = GetWorld()->GetTimeSeconds();

		OnTargetLost(LostActor);
	}
	else if (bTargetVisible)
	{
		bTargetVisible = false;
	}
}

void ABeastAIController::OnTargetSpotted(AActor* NewTarget)
{
	Beast->NotifyTargetSpotted(NewTarget);

	if (Beast->Temperament == EBeastTemperament::Skittish)
	{
		StartFlee(NewTarget);
	}
	else if (Beast->Temperament == EBeastTemperament::Aggressive
		&& State != EBeastAIState::Chase && State != EBeastAIState::Attack
		&& GetWorld()->GetTimeSeconds() >= ReaggroAllowedTime)
	{
		StartChase(NewTarget, Beast->bNoticeBeforeChase);
	}
}

void ABeastAIController::OnTargetLost(AActor* LostTarget)
{
	Beast->NotifyTargetLost(LostTarget);
}

// ---------------------------------------------------------------------------
// Debug
// ---------------------------------------------------------------------------

void ABeastAIController::DrawDebug() const
{
#if ENABLE_DRAW_DEBUG
	const UWorld* World = GetWorld();
	const FVector Location = Beast->GetActorLocation();
	const FVector Forward = Beast->GetActorForwardVector();

	// state text
	const UEnum* StateEnum = StaticEnum<EBeastAIState>();
	FString Text = StateEnum->GetNameStringByValue(static_cast<int64>(State));
	if (bIdleWaiting)
	{
		Text += TEXT(" (waiting)");
	}
	if (bTargetVisible)
	{
		Text += TEXT("\nSEES PLAYER");
	}
	DrawDebugString(World, Location + FVector(0.0f, 0.0f, 130.0f), Text, nullptr, bTargetVisible ? FColor::Red : FColor::White, 0.0f, true, 1.2f);

	// sight radius and field of view
	const FColor SightColor = bTargetVisible ? FColor::Red : FColor::Yellow;
	const float HalfHeight = Beast->GetCapsuleComponent() ? Beast->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.0f;
	const FVector FloorLocation = Location - FVector(0.0f, 0.0f, HalfHeight - 2.0f);
	const FVector FlatForward = Forward.GetSafeNormal2D();
	DrawDebugCircle(World, FloorLocation, Beast->SightRadius, 48, SightColor, false, -1.0f, 0, 2.0f, FVector::ForwardVector, FVector::RightVector, false);
	if (Beast->VisionHalfAngle < 180.0f)
	{
		const FVector Left = FlatForward.RotateAngleAxis(-Beast->VisionHalfAngle, FVector::UpVector);
		const FVector Right = FlatForward.RotateAngleAxis(Beast->VisionHalfAngle, FVector::UpVector);
		DrawDebugLine(World, FloorLocation, FloorLocation + Left * Beast->SightRadius, SightColor, false, -1.0f, 0, 2.0f);
		DrawDebugLine(World, FloorLocation, FloorLocation + Right * Beast->SightRadius, SightColor, false, -1.0f, 0, 2.0f);
	}

	// home and wander radius
	if (CVarBeastsDebugShowHome.GetValueOnGameThread())
	{
		const FVector Home = Beast->GetHomeLocation();
		DrawDebugSphere(World, Home, 25.0f, 8, FColor::Green, false, -1.0f, 0, 2.0f);
		if (GetEffectiveIdleMovement() == EBeastIdleMovement::WanderAroundHome)
		{
			DrawDebugCircle(World, Home, Beast->WanderRadius, 48, FColor::Green, false, -1.0f, 0, 2.0f, FVector::ForwardVector, FVector::RightVector, false);
		}
	}

	// current movement goal
	if (bHasMoveGoal)
	{
		DrawDebugLine(World, Location, MoveGoal, FColor::Cyan, false, -1.0f, 0, 2.0f);
		DrawDebugSphere(World, MoveGoal, 20.0f, 8, FColor::Cyan, false, -1.0f, 0, 2.0f);
	}

	// herd: who we follow
	if (const ABeastCharacter* Leader = Beast->GetValidHerdLeader())
	{
		DrawDebugLine(World, Location, Leader->GetActorLocation(), FColor::Emerald, false, -1.0f, 0, 1.0f);
	}

	// chasing: attack reach and give-up info
	if (State == EBeastAIState::Chase || State == EBeastAIState::Attack)
	{
		const float Reach = Beast->GetCapsuleComponent()->GetScaledCapsuleRadius() + Beast->AttackRange;
		DrawDebugCircle(World, FloorLocation, Reach, 32, FColor::Purple, false, -1.0f, 0, 2.0f, FVector::ForwardVector, FVector::RightVector, false);

		FString Info;
		const float Now = World->GetTimeSeconds();
		if (Beast->Temperament == EBeastTemperament::Defensive && Beast->DefensiveGiveUpTime > 0.0f)
		{
			Info = FString::Printf(TEXT("gives up in %.1fs"), FMath::Max(0.0f, Beast->DefensiveGiveUpTime - (Now - LastProvokeTime)));
		}
		else if (Beast->Temperament == EBeastTemperament::Aggressive && Beast->AggressiveGiveUpMode == EBeastGiveUpMode::LostSightForTime && !bTargetVisible)
		{
			Info = FString::Printf(TEXT("lost sight, gives up in %.1fs"), FMath::Max(0.0f, Beast->LoseSightGiveUpTime - (Now - LastSeenTime)));
		}

		if (!Info.IsEmpty())
		{
			DrawDebugString(World, Location + FVector(0.0f, 0.0f, 100.0f), Info, nullptr, FColor::Red, 0.0f, true, 1.0f);
		}
	}

	// fleeing: who from, and time left until calm
	if (State == EBeastAIState::Flee)
	{
		DrawDebugLine(World, Location, GetThreatLocation(), FColor::Magenta, false, -1.0f, 0, 1.5f);
		const float CalmIn = FMath::Max(0.0f, Beast->FleeCalmDownTime - (World->GetTimeSeconds() - LastScareTime));
		DrawDebugString(World, Location + FVector(0.0f, 0.0f, 100.0f), FString::Printf(TEXT("calm in %.1fs"), CalmIn), nullptr, FColor::Magenta, 0.0f, true, 1.0f);
	}

	// last known player position
	if (CVarBeastsDebugShowLastKnown.GetValueOnGameThread() && Target.IsValid() && !bTargetVisible)
	{
		DrawDebugSphere(World, LastKnownTargetLocation, 30.0f, 8, FColor::Orange, false, -1.0f, 0, 2.0f);
	}
#endif
}
