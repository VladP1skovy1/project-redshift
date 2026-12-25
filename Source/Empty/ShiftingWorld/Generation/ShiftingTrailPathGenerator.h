#pragma once

#include "CoreMinimal.h"
#include "ShiftingWorld/Data/ShiftingWorldTypes.h"

class UShiftingTrailDefinition;

/**
 * Complete pre-computed geometry of an active trail, partitioned by chunk coordinate.
 * Stored by UShiftingWorldDirector so arbitrarily long trails stay continuous across streaming boundaries.
 */
struct EMPTY_API FGeneratedTrailLayout
{
	TObjectPtr<const UShiftingTrailDefinition> Definition = nullptr;

	/** Unique chunk coordinates traversed by this trail in forward order from start [0] to Final Object [N-1]. */
	TArray<FIntPoint> OrderedChunkCoords;

	/** Waypoint placements bucketed by containing chunk coordinate. */
	TMap<FIntPoint, TArray<FChunkTrailWaypoint>> WaypointsByChunk;

	/** Chunk coordinate hosting the Final Object. */
	FIntPoint FinalObjectChunkCoord = FIntPoint::ZeroValue;

	/** World-space XY position of the Final Object. */
	FVector2D FinalObjectWorldPos2D = FVector2D::ZeroVector;

	/** Forward tangent direction along the end of the trail. */
	FVector2D FinalObjectForward2D = FVector2D(1.0, 0.0);

	/** Ordered 2D spine points (waypoints + final goal) used for debug rendering and validation. */
	TArray<FVector2D> SpinePoints2D;

	bool bIsValid = false;
};

/**
 * Stateless procedural generator producing organic, twisting trail curves that never turn back on themselves.
 */
class EMPTY_API FShiftingTrailPathGenerator
{
public:

	/**
	 * Generates a deterministic curved non-backtracking trail starting at StartWorldPos2D
	 * and progressing generally along BaseForward2D.
	 */
	static FGeneratedTrailLayout GenerateTrailLayout(
		const UShiftingTrailDefinition* Definition,
		const FVector2D& StartWorldPos2D,
		const FVector2D& BaseForward2D,
		double ChunkSize,
		int32 Seed);
};
