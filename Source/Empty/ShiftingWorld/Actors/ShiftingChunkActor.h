#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftingWorld/Data/ShiftingWorldTypes.h"
#include "ShiftingChunkActor.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UProceduralMeshComponent;
class UShiftingBiomeConfig;

/**
 * Pooled terrain chunk actor consisting of a seamless procedural ground mesh
 * plus reusable GPU-instanced HISM components for grass, trees, rocks, and props.
 */
UCLASS(Blueprintable)
class EMPTY_API AShiftingChunkActor : public AActor
{
	GENERATED_BODY()

public:

	AShiftingChunkActor();

protected:

	/** Procedural ground mesh stitched seamlessly with neighboring chunks via FShiftingTerrainSampler. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UProceduralMeshComponent> GroundMesh;

	/** Reusable HISM components matching the PropLayers array of the active UShiftingBiomeConfig. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> PropHISMComponents;

	/** Descriptor describing this chunk's current grid coordinate, seed, and role. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Shifting World")
	FChunkDescriptor CurrentDescriptor;

	/** World time (seconds) when this chunk was last built or shifted. */
	float LastRebuildTime = -1000.0f;

	/** Number of times this pooled chunk has been built (useful for debug visualization). */
	int32 RebuildCount = 0;

	/** Cached triangle index buffer reused whenever MeshGridResolution is unchanged. */
	TArray<int32> CachedTriangles;
	int32 CachedGridResolution = 0;

public:

	/** Prepares/reuses HISM components and ground material for InBiome. */
	void ConfigureForBiome(const UShiftingBiomeConfig* InBiome);

	/**
	 * Relocates this pooled chunk to InDescriptor.GridCoord, regenerates its ground mesh,
	 * and scatters all biome prop/foliage layers using InDescriptor.Seed.
	 */
	void RebuildChunk(
		const FChunkDescriptor& InDescriptor,
		const UShiftingBiomeConfig* InBiome,
		double ChunkSize,
		int32 GridResolution,
		float CurrentWorldTime);

	/** Clears all prop instances and hides this chunk when returned to the idle pool. */
	void DeactivateToPool();

	/** Returns the chunk's current descriptor. */
	UFUNCTION(BlueprintPure, Category = "Shifting World")
	const FChunkDescriptor& GetDescriptor() const { return CurrentDescriptor; }

	/** Returns mutable access to the descriptor (e.g., for Director pinning/unpinning). */
	FChunkDescriptor& GetMutableDescriptor() { return CurrentDescriptor; }

	/** Returns the world timestamp when this chunk was last built or shifted. */
	float GetLastRebuildTime() const { return LastRebuildTime; }

	/** Returns how many times this chunk actor has been rebuilt. */
	int32 GetRebuildCount() const { return RebuildCount; }

private:

	void EnsureTriangleCache(int32 GridResolution);
	void BuildTerrainMesh(const FChunkDescriptor& InDescriptor, const UShiftingBiomeConfig* InBiome, double ChunkSize, int32 GridResolution);
	void PopulatePropLayers(const FChunkDescriptor& InDescriptor, const UShiftingBiomeConfig* InBiome, double ChunkSize);
};
