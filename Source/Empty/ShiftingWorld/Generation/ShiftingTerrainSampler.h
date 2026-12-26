#pragma once

#include "CoreMinimal.h"
#include "ShiftingWorld/Data/ShiftingWorldTypes.h"

/**
 * Stateless, deterministic terrain height & normal sampler shared across all shifting chunks.
 * Guarantees seamless border continuity between adjacent chunks, including when one chunk flattens its interior for a PoI.
 */
class EMPTY_API FShiftingTerrainSampler
{
public:

	/** Samples continuous 2D FBM height (in cm) at any world (X, Y). */
	static float SampleBaseHeight(double WorldX, double WorldY, const FShiftingNoiseConfig& Noise);

	/**
	 * Samples height (in cm) for a specific chunk descriptor.
	 * Applies smooth interior flattening when Descriptor.bFlattenInterior is true while preserving exact border heights.
	 */
	static float SampleChunkHeight(
		double WorldX,
		double WorldY,
		const FChunkDescriptor& Descriptor,
		double ChunkSize,
		const FShiftingNoiseConfig& Noise);

	/** Samples the unit surface normal at (WorldX, WorldY) via central differences so shading is seamless across edges. */
	static FVector SampleChunkNormal(
		double WorldX,
		double WorldY,
		const FChunkDescriptor& Descriptor,
		double ChunkSize,
		const FShiftingNoiseConfig& Noise,
		double SampleStep = 25.0);

	/** Converts a world-space position into its containing integer chunk coordinate (handles negative coords cleanly). */
	static FIntPoint WorldToChunkCoord(const FVector& WorldLocation, double ChunkSize);

	/** Returns the world-space minimum corner (X, Y, 0) of GridCoord. */
	static FVector ChunkCoordToWorldOrigin(const FIntPoint& GridCoord, double ChunkSize);

	/** Returns the world-space center (X, Y, 0) of GridCoord. */
	static FVector ChunkCoordToWorldCenter(const FIntPoint& GridCoord, double ChunkSize);
};
