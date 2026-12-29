#include "ShiftingWorld/Director/ShiftingWorldDirector.h"
#include "ShiftingWorld/Data/ShiftingTrailDefinition.h"
#include "ShiftingWorld/Generation/ShiftingTerrainSampler.h"
#include "Session/PlayerSessionStateSubsystem.h"
#include "Empty.h"

UShiftingWorldDirector::UShiftingWorldDirector()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UShiftingWorldDirector::BeginPlay()
{
	Super::BeginPlay();

	const int32 StartSeed = bUseRandomInitialSeed ? FMath::Rand() : FixedInitialSeed;
	InitializeSeed(StartSeed);

	if (const UPlayerSessionStateSubsystem* SessionSubsystem = UPlayerSessionStateSubsystem::Get(this))
	{
		SessionSubsystem->SyncCompletedTrailsToSet(CompletedTrailIds);
	}
}

void UShiftingWorldDirector::InitializeSeed(int32 Seed)
{
	GenerationCounter = Seed;
	DirectorRandom.Initialize(Seed ^ 0x5A17C3);
}

void UShiftingWorldDirector::SetAvailableTrails(const TArray<TObjectPtr<UShiftingTrailDefinition>>& InTrails)
{
	AvailableTrails = InTrails;
}

FChunkDescriptor UShiftingWorldDirector::RequestChunkDescriptor(
	const FIntPoint& GridCoord,
	const FIntPoint& PlayerChunk,
	const FVector& CameraForward2D,
	double ChunkSize,
	const FShiftingNoiseConfig& BiomeNoise)
{
	FChunkDescriptor Descriptor;
	Descriptor.GridCoord = GridCoord;
	Descriptor.Seed = AllocateNextSeed();
	Descriptor.Role = EChunkRole::Wilderness;
	Descriptor.bIsPinned = false;

	if (!bHasActiveTrail || !ActiveTrailLayout.bIsValid || !ActiveTrailLayout.Definition)
	{
		return Descriptor;
	}

	const int32 TrailIdx = ActiveTrailLayout.OrderedChunkCoords.IndexOfByKey(GridCoord);
	if (TrailIdx == INDEX_NONE)
	{
		return Descriptor;
	}

	// Do not repopulate already-passed trail chunks behind the player's progress.
	if (FurthestVisitedChunkIndex != INDEX_NONE && TrailIdx < FurthestVisitedChunkIndex)
	{
		return Descriptor;
	}

	const UShiftingTrailDefinition* TrailDef = ActiveTrailLayout.Definition;
	const FVector ChunkOrigin = FShiftingTerrainSampler::ChunkCoordToWorldOrigin(GridCoord, ChunkSize);
	const bool bIsFinalChunk = (GridCoord == ActiveTrailLayout.FinalObjectChunkCoord);

	Descriptor.Role = bIsFinalChunk ? EChunkRole::PointOfInterest : EChunkRole::Trail;
	Descriptor.TrailThemeId = TrailDef->GetEffectiveTrailId();
	Descriptor.TrailPayload.TrailDefinition = TrailDef;

	if (const TArray<FChunkTrailWaypoint>* ChunkWaypoints = ActiveTrailLayout.WaypointsByChunk.Find(GridCoord))
	{
		Descriptor.TrailPayload.Waypoints = *ChunkWaypoints;

		for (const FChunkTrailWaypoint& Waypoint : *ChunkWaypoints)
		{
			if (!TrailDef->WaypointMeshes.IsValidIndex(Waypoint.MeshIndex))
			{
				continue;
			}

			FChunkExclusionZone Zone;
			Zone.LocalPosition = FVector2D(Waypoint.WorldPosition2D.X - ChunkOrigin.X, Waypoint.WorldPosition2D.Y - ChunkOrigin.Y);
			Zone.Radius = TrailDef->WaypointMeshes[Waypoint.MeshIndex].ClearanceRadius;
			Zone.bClearNonCollidingProps = false;
			Descriptor.ExclusionZones.Add(Zone);
		}
	}

	if (bIsFinalChunk)
	{
		Descriptor.TrailPayload.bHasFinalObject = true;
		Descriptor.TrailPayload.FinalObjectWorldPos2D = ActiveTrailLayout.FinalObjectWorldPos2D;
		Descriptor.TrailPayload.FinalObjectForward2D = ActiveTrailLayout.FinalObjectForward2D;

		const FVector2D FinalLocalPos(
			ActiveTrailLayout.FinalObjectWorldPos2D.X - ChunkOrigin.X,
			ActiveTrailLayout.FinalObjectWorldPos2D.Y - ChunkOrigin.Y);

		if (TrailDef->bClearPropsAroundFinal)
		{
			FChunkExclusionZone FinalZone;
			FinalZone.LocalPosition = FinalLocalPos;
			FinalZone.Radius = TrailDef->FinalClearingRadius;
			FinalZone.bClearNonCollidingProps = true;
			Descriptor.ExclusionZones.Add(FinalZone);
		}
		else
		{
			// Even without a full clearing, keep trees/boulders from colliding directly on top of the Final Object.
			FChunkExclusionZone TightGoalZone;
			TightGoalZone.LocalPosition = FinalLocalPos;
			TightGoalZone.Radius = 110.0f;
			TightGoalZone.bClearNonCollidingProps = false;
			Descriptor.ExclusionZones.Add(TightGoalZone);
		}

		if (TrailDef->bFlattenFinalArea)
		{
			Descriptor.bFlattenInterior = true;
			Descriptor.FlattenTargetZ = FShiftingTerrainSampler::SampleBaseHeight(
				ActiveTrailLayout.FinalObjectWorldPos2D.X,
				ActiveTrailLayout.FinalObjectWorldPos2D.Y,
				BiomeNoise);
			Descriptor.FlattenBlendMargin = TrailDef->FinalFlattenBlendMargin;
		}
	}

	LoadedTrailChunks.Add(GridCoord);
	return Descriptor;
}

bool UShiftingWorldDirector::CanShiftChunk(const FChunkDescriptor& Descriptor) const
{
	return !Descriptor.bIsPinned;
}

void UShiftingWorldDirector::UpdateDirector(
	float DeltaTime,
	const FVector& PlayerLocation,
	const FVector& CameraForward2D,
	const FIntPoint& PlayerChunk)
{
	// Track player progress along the active trail so already-passed chunks can safely dissolve behind them.
	if (bHasActiveTrail && ActiveTrailLayout.bIsValid)
	{
		const int32 VisitedIdx = ActiveTrailLayout.OrderedChunkCoords.IndexOfByKey(PlayerChunk);
		if (VisitedIdx != INDEX_NONE && VisitedIdx > FurthestVisitedChunkIndex)
		{
			FurthestVisitedChunkIndex = VisitedIdx;
		}
	}

	// Track cumulative player turning so turning around triggers a behind-the-back trail spawn opportunity.
	const FVector SafeFwd = FVector(CameraForward2D.X, CameraForward2D.Y, 0.0).GetSafeNormal();
	if (!SafeFwd.IsNearlyZero())
	{
		if (LastTurnReferenceForward2D.IsNearlyZero())
		{
			LastTurnReferenceForward2D = SafeFwd;
		}
		else
		{
			const float CosThreshold = FMath::Cos(FMath::DegreesToRadians(TurnAroundAngleThreshold));
			if (FVector::DotProduct(SafeFwd, LastTurnReferenceForward2D) <= CosThreshold)
			{
				LastTurnReferenceForward2D = SafeFwd;
				bPendingTurnAroundRoll = true;
			}
		}
	}
}

bool UShiftingWorldDirector::ConsumePendingTurnAroundRoll()
{
	if (bPendingTurnAroundRoll)
	{
		bPendingTurnAroundRoll = false;
		return true;
	}
	return false;
}

bool UShiftingWorldDirector::TrySpawnTrailBehindPlayer(
	const FVector& PlayerLocation,
	const FVector& CameraForward2D,
	const FIntPoint& PlayerChunk,
	double ChunkSize,
	float CurrentWorldTime,
	TArray<FIntPoint>& OutTrailCoords,
	bool bForceSpawn)
{
	OutTrailCoords.Reset();

	if (!bEnableTrails || !bAllowBehindPlayerTrailSpawn || bHasActiveTrail)
	{
		return false;
	}

	if (!bForceSpawn && CurrentWorldTime < NextAllowedTrailSpawnTime)
	{
		return false;
	}

	if (!bForceSpawn && DirectorRandom.FRand() > BehindTrailSpawnChance)
	{
		return false;
	}

	const UShiftingTrailDefinition* ChosenTrail = SelectRandomUncompletedTrail();
	if (!ChosenTrail)
	{
		return false;
	}

	const FVector2D Fwd2D = FVector2D(CameraForward2D.X, CameraForward2D.Y).GetSafeNormal();
	if (Fwd2D.IsNearlyZero())
	{
		return false;
	}

	const FVector2D BehindDir = -Fwd2D;
	const FVector2D StartPos2D = FVector2D(PlayerLocation.X, PlayerLocation.Y) + (BehindDir * static_cast<double>(BehindTrailStartDistance));
	const FIntPoint StartCoord = FShiftingTerrainSampler::WorldToChunkCoord(FVector(StartPos2D.X, StartPos2D.Y, 0.0), ChunkSize);

	// Never start a behind-the-back trail inside the player's own current chunk.
	if (StartCoord == PlayerChunk)
	{
		return false;
	}

	FGeneratedTrailLayout Layout = FShiftingTrailPathGenerator::GenerateTrailLayout(
		ChosenTrail,
		StartPos2D,
		BehindDir,
		ChunkSize,
		AllocateNextSeed());

	if (!Layout.bIsValid || Layout.OrderedChunkCoords.Contains(PlayerChunk))
	{
		return false;
	}

	bHasActiveTrail = true;
	ActiveTrailLayout = MoveTemp(Layout);
	FurthestVisitedChunkIndex = INDEX_NONE;
	LoadedTrailChunks.Reset();
	ActiveFinalActor.Reset();

	OutTrailCoords = ActiveTrailLayout.OrderedChunkCoords;

	UE_LOG(LogEmpty, Log, TEXT("Spawned shifting trail '%s' behind player (%d chunks, %d spine points)."),
		*ChosenTrail->GetEffectiveTrailId().ToString(),
		ActiveTrailLayout.OrderedChunkCoords.Num(),
		ActiveTrailLayout.SpinePoints2D.Num());

	return true;
}

bool UShiftingWorldDirector::TrySpawnTrailAheadOfPlayer(
	const FVector& PlayerLocation,
	const FVector& CameraForward2D,
	int32 ActiveGridRadius,
	double ChunkSize,
	float CurrentWorldTime,
	bool bForceSpawn)
{
	if (!bEnableTrails || !bAllowAheadTrailSpawn || bHasActiveTrail)
	{
		return false;
	}

	if (!bForceSpawn && CurrentWorldTime < NextAllowedTrailSpawnTime)
	{
		return false;
	}

	if (!bForceSpawn && DirectorRandom.FRand() > AheadTrailSpawnChance)
	{
		return false;
	}

	const UShiftingTrailDefinition* ChosenTrail = SelectRandomUncompletedTrail();
	if (!ChosenTrail)
	{
		return false;
	}

	const FVector2D Fwd2D = FVector2D(CameraForward2D.X, CameraForward2D.Y).GetSafeNormal();
	if (Fwd2D.IsNearlyZero())
	{
		return false;
	}

	// Start deep inside the newly streaming forward fog ring.
	const double AheadStartDist = FMath::Max(ChunkSize, (static_cast<double>(ActiveGridRadius) - 0.35) * ChunkSize);
	const FVector2D StartPos2D = FVector2D(PlayerLocation.X, PlayerLocation.Y) + (Fwd2D * AheadStartDist);

	FGeneratedTrailLayout Layout = FShiftingTrailPathGenerator::GenerateTrailLayout(
		ChosenTrail,
		StartPos2D,
		Fwd2D,
		ChunkSize,
		AllocateNextSeed());

	if (!Layout.bIsValid)
	{
		return false;
	}

	bHasActiveTrail = true;
	ActiveTrailLayout = MoveTemp(Layout);
	FurthestVisitedChunkIndex = INDEX_NONE;
	LoadedTrailChunks.Reset();
	ActiveFinalActor.Reset();

	UE_LOG(LogEmpty, Log, TEXT("Scheduled shifting trail '%s' ahead in unexplored fog (%d chunks)."),
		*ChosenTrail->GetEffectiveTrailId().ToString(),
		ActiveTrailLayout.OrderedChunkCoords.Num());

	return true;
}

void UShiftingWorldDirector::RegisterSpawnedFinalActor(AActor* FinalActor)
{
	if (bHasActiveTrail && FinalActor)
	{
		ActiveFinalActor = FinalActor;
	}
}

bool UShiftingWorldDirector::NotifyChunkShiftingBehindPlayer(
	const FIntPoint& Coord,
	float CurrentWorldTime,
	TArray<FIntPoint>& OutDissolvedTrailCoords)
{
	OutDissolvedTrailCoords.Reset();

	// Only dissolve if this chunk had ALREADY been built with trail waypoints/goal (not on its initial trail build).
	if (!LoadedTrailChunks.Contains(Coord) || !IsUnvisitedTrailChunk(Coord))
	{
		return false;
	}

	DissolveActiveTrail(CurrentWorldTime, OutDissolvedTrailCoords);
	return true;
}

bool UShiftingWorldDirector::NotifyChunkUnloaded(
	const FChunkDescriptor& Descriptor,
	float CurrentWorldTime,
	TArray<FIntPoint>& OutDissolvedTrailCoords)
{
	OutDissolvedTrailCoords.Reset();

	if (!bHasActiveTrail)
	{
		return false;
	}

	const bool bWasLoaded = LoadedTrailChunks.Remove(Descriptor.GridCoord) > 0;
	if (bWasLoaded && IsUnvisitedTrailChunk(Descriptor.GridCoord))
	{
		DissolveActiveTrail(CurrentWorldTime, OutDissolvedTrailCoords);
		return true;
	}

	return false;
}

bool UShiftingWorldDirector::HandlePlayerInteractedWithActor(AActor* TargetActor, float CurrentWorldTime)
{
	if (!bHasActiveTrail || !TargetActor || !ActiveTrailLayout.Definition)
	{
		return false;
	}

	// Pass bEvenIfPendingKill = true because pickups/collectibles call Destroy() inside Interact() right before OnInteractedWithActor fires.
	if (TargetActor != ActiveFinalActor.Get(true))
	{
		return false;
	}

	const FName CompletedId = ActiveTrailLayout.Definition->GetEffectiveTrailId();
	CompletedTrailIds.Add(CompletedId);

	if (UPlayerSessionStateSubsystem* SessionSubsystem = UPlayerSessionStateSubsystem::Get(this))
	{
		SessionSubsystem->MarkTrailCompleted(CompletedId);
	}

	UE_LOG(LogEmpty, Log, TEXT("Completed shifting trail '%s' - it will not appear again."), *CompletedId.ToString());

	// Clear active state so another uncompleted trail can later appear (existing waypoints fade naturally on later shifts).
	bHasActiveTrail = false;
	ActiveTrailLayout = FGeneratedTrailLayout();
	FurthestVisitedChunkIndex = INDEX_NONE;
	LoadedTrailChunks.Reset();
	ActiveFinalActor.Reset();
	NextAllowedTrailSpawnTime = CurrentWorldTime + TrailSpawnCooldown;

	return true;
}

void UShiftingWorldDirector::DissolveActiveTrail(float CurrentWorldTime, TArray<FIntPoint>& OutDissolvedTrailCoords)
{
	OutDissolvedTrailCoords.Reset();

	if (!bHasActiveTrail)
	{
		return;
	}

	const FName TrailName = ActiveTrailLayout.Definition
		? ActiveTrailLayout.Definition->GetEffectiveTrailId()
		: NAME_None;

	OutDissolvedTrailCoords = ActiveTrailLayout.OrderedChunkCoords;

	bHasActiveTrail = false;
	ActiveTrailLayout = FGeneratedTrailLayout();
	FurthestVisitedChunkIndex = INDEX_NONE;
	LoadedTrailChunks.Reset();
	ActiveFinalActor.Reset();
	NextAllowedTrailSpawnTime = CurrentWorldTime + TrailSpawnCooldown;

	UE_LOG(LogEmpty, Log, TEXT("Dissolved active shifting trail '%s' after an unvisited trail chunk was lost behind the player."),
		*TrailName.ToString());
}

int32 UShiftingWorldDirector::AllocateNextSeed()
{
	GenerationCounter += 7919;
	return (GenerationCounter == 0) ? 7919 : GenerationCounter;
}

const UShiftingTrailDefinition* UShiftingWorldDirector::SelectRandomUncompletedTrail()
{
	TArray<const UShiftingTrailDefinition*> Candidates;
	float TotalWeight = 0.0f;

	for (const TObjectPtr<UShiftingTrailDefinition>& TrailDef : AvailableTrails)
	{
		if (!TrailDef || !TrailDef->IsValidTrail())
		{
			continue;
		}

		if (CompletedTrailIds.Contains(TrailDef->GetEffectiveTrailId()))
		{
			continue;
		}

		Candidates.Add(TrailDef.Get());
		TotalWeight += FMath::Max(0.01f, TrailDef->SpawnWeight);
	}

	if (Candidates.IsEmpty() || TotalWeight <= 0.0f)
	{
		return nullptr;
	}

	float Roll = DirectorRandom.FRandRange(0.0f, TotalWeight);
	for (const UShiftingTrailDefinition* Candidate : Candidates)
	{
		Roll -= FMath::Max(0.01f, Candidate->SpawnWeight);
		if (Roll <= 0.0f)
		{
			return Candidate;
		}
	}

	return Candidates.Last();
}

bool UShiftingWorldDirector::IsUnvisitedTrailChunk(const FIntPoint& Coord) const
{
	if (!bHasActiveTrail || !ActiveTrailLayout.bIsValid)
	{
		return false;
	}

	const int32 TrailIdx = ActiveTrailLayout.OrderedChunkCoords.IndexOfByKey(Coord);
	if (TrailIdx == INDEX_NONE)
	{
		return false;
	}

	return (FurthestVisitedChunkIndex == INDEX_NONE) || (TrailIdx > FurthestVisitedChunkIndex);
}
