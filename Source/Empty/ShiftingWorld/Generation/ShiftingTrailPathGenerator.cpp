#include "ShiftingWorld/Generation/ShiftingTrailPathGenerator.h"
#include "ShiftingWorld/Data/ShiftingTrailDefinition.h"
#include "ShiftingWorld/Generation/ShiftingTerrainSampler.h"

FGeneratedTrailLayout FShiftingTrailPathGenerator::GenerateTrailLayout(
	const UShiftingTrailDefinition* Definition,
	const FVector2D& StartWorldPos2D,
	const FVector2D& BaseForward2D,
	double ChunkSize,
	int32 Seed)
{
	FGeneratedTrailLayout Layout;
	if (!Definition || ChunkSize <= KINDA_SMALL_NUMBER)
	{
		return Layout;
	}

	// Collect valid waypoint mesh indices (up to MaxWaypointMeshes = 5).
	TArray<int32, TInlineAllocator<UShiftingTrailDefinition::MaxWaypointMeshes>> ValidMeshIndices;
	const int32 UsableCount = Definition->GetUsableWaypointMeshCount();
	for (int32 i = 0; i < UsableCount; ++i)
	{
		if (Definition->WaypointMeshes[i].Mesh != nullptr)
		{
			ValidMeshIndices.Add(i);
		}
	}

	if (ValidMeshIndices.IsEmpty())
	{
		return Layout;
	}

	const FVector2D BaseDir = BaseForward2D.GetSafeNormal();
	if (BaseDir.IsNearlyZero())
	{
		return Layout;
	}

	FRandomStream Stream(Seed);

	const double MinLength = FMath::Max(500.0, FMath::Min(Definition->TrailLengthRange.X, Definition->TrailLengthRange.Y));
	const double MaxLength = FMath::Max(MinLength, FMath::Max(Definition->TrailLengthRange.X, Definition->TrailLengthRange.Y));
	const double TargetLength = Stream.FRandRange(MinLength, MaxLength);

	const double MinSpacing = FMath::Max(100.0, FMath::Min(Definition->WaypointSpacingRange.X, Definition->WaypointSpacingRange.Y));
	const double MaxSpacing = FMath::Max(MinSpacing, FMath::Max(Definition->WaypointSpacingRange.X, Definition->WaypointSpacingRange.Y));

	const double MaxStepTurnRad = FMath::DegreesToRadians(FMath::Clamp(Definition->MaxTurnAnglePerStep, 0.0f, 60.0f));
	// Strictly below 85 deg so Cos(Deviation) > 0 everywhere -> mathematically impossible to backtrack.
	const double MaxDeviationRad = FMath::DegreesToRadians(FMath::Clamp(Definition->MaxHeadingDeviation, 0.0f, 80.0f));

	const double BaseAngle = FMath::Atan2(BaseDir.Y, BaseDir.X);
	double CurrentAngle = BaseAngle;
	double DistanceTraveled = 0.0;
	FVector2D CurrentPos = StartWorldPos2D;

	Layout.Definition = Definition;
	TSet<FIntPoint> SeenChunks;

	auto RegisterChunkInOrder = [&Layout, &SeenChunks](const FIntPoint& Coord)
	{
		if (!SeenChunks.Contains(Coord))
		{
			SeenChunks.Add(Coord);
			Layout.OrderedChunkCoords.Add(Coord);
		}
	};

	auto MakeWaypoint = [&](const FVector2D& Pos, double HeadingRad) -> FChunkTrailWaypoint
	{
		const int32 ChosenMeshIdx = ValidMeshIndices[Stream.RandRange(0, ValidMeshIndices.Num() - 1)];
		const FShiftingTrailWaypointMesh& MeshCfg = Definition->WaypointMeshes[ChosenMeshIdx];

		const double MinScale = FMath::Max(0.05, FMath::Min(MeshCfg.ScaleRange.X, MeshCfg.ScaleRange.Y));
		const double MaxScale = FMath::Max(MinScale, FMath::Max(MeshCfg.ScaleRange.X, MeshCfg.ScaleRange.Y));

		FChunkTrailWaypoint Waypoint;
		Waypoint.MeshIndex = ChosenMeshIdx;
		Waypoint.WorldPosition2D = Pos;
		Waypoint.ForwardDirection2D = FVector2D(FMath::Cos(HeadingRad), FMath::Sin(HeadingRad));
		Waypoint.Scale = static_cast<float>(Stream.FRandRange(MinScale, MaxScale));
		Waypoint.YawDegrees = MeshCfg.bRandomYaw
			? Stream.FRandRange(0.0f, 360.0f)
			: static_cast<float>(FMath::RadiansToDegrees(HeadingRad));

		return Waypoint;
	};

	// Place the starting waypoint marker at StartWorldPos2D.
	{
		const FIntPoint StartCoord = FShiftingTerrainSampler::WorldToChunkCoord(FVector(CurrentPos.X, CurrentPos.Y, 0.0), ChunkSize);
		RegisterChunkInOrder(StartCoord);
		Layout.WaypointsByChunk.FindOrAdd(StartCoord).Add(MakeWaypoint(CurrentPos, CurrentAngle));
		Layout.SpinePoints2D.Add(CurrentPos);
	}

	// March forward with smooth random curves bounded within [BaseAngle - MaxDeviation, BaseAngle + MaxDeviation].
	constexpr int32 HardMaxSteps = 512;
	for (int32 StepIdx = 0; StepIdx < HardMaxSteps && DistanceTraveled < TargetLength; ++StepIdx)
	{
		const double StepDist = Stream.FRandRange(MinSpacing, MaxSpacing);
		const double RemainingDist = TargetLength - DistanceTraveled;

		// Apply smooth heading bend while strictly preventing backtracking.
		const double TurnDelta = Stream.FRandRange(-MaxStepTurnRad, MaxStepTurnRad);
		const double ClampedOffset = FMath::Clamp((CurrentAngle - BaseAngle) + TurnDelta, -MaxDeviationRad, MaxDeviationRad);
		CurrentAngle = BaseAngle + ClampedOffset;

		const FVector2D StepDir(FMath::Cos(CurrentAngle), FMath::Sin(CurrentAngle));

		if (StepDist >= RemainingDist)
		{
			// Final step reaches the Final Object location.
			CurrentPos += StepDir * RemainingDist;
			DistanceTraveled = TargetLength;
			break;
		}

		CurrentPos += StepDir * StepDist;
		DistanceTraveled += StepDist;

		const FIntPoint StepCoord = FShiftingTerrainSampler::WorldToChunkCoord(FVector(CurrentPos.X, CurrentPos.Y, 0.0), ChunkSize);
		RegisterChunkInOrder(StepCoord);
		Layout.WaypointsByChunk.FindOrAdd(StepCoord).Add(MakeWaypoint(CurrentPos, CurrentAngle));
		Layout.SpinePoints2D.Add(CurrentPos);
	}

	// Record Final Object at the trail terminus.
	const FIntPoint FinalCoord = FShiftingTerrainSampler::WorldToChunkCoord(FVector(CurrentPos.X, CurrentPos.Y, 0.0), ChunkSize);
	RegisterChunkInOrder(FinalCoord);

	// Ensure FinalObjectChunkCoord is always the last entry in OrderedChunkCoords.
	if (Layout.OrderedChunkCoords.Last() != FinalCoord)
	{
		Layout.OrderedChunkCoords.Remove(FinalCoord);
		Layout.OrderedChunkCoords.Add(FinalCoord);
	}

	Layout.FinalObjectChunkCoord = FinalCoord;
	Layout.FinalObjectWorldPos2D = CurrentPos;
	Layout.FinalObjectForward2D = FVector2D(FMath::Cos(CurrentAngle), FMath::Sin(CurrentAngle));
	Layout.SpinePoints2D.Add(CurrentPos);
	Layout.bIsValid = true;

	return Layout;
}
