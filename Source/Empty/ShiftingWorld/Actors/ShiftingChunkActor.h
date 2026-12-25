#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftingWorld/Data/ShiftingWorldTypes.h"
#include "ShiftingChunkActor.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UInstancedStaticMeshComponent;
class UProceduralMeshComponent;
class UShiftingBiomeConfig;

/**
 * Pooled terrain chunk actor consisting of a seamless procedural ground mesh,
 * reusable GPU-instanced HISM components for biome foliage/props,
 * reusable ISM components for trail waypoint markers, and an optional spawned Final Object goal actor.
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

	/** Reusable ISM components (up to 5) rendering trail waypoint meshes inside this chunk. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> WaypointISMComponents;

	/** Final Object actor spawned when this chunk hosts a trail's goal (destroyed on chunk recycle or trail dissolution). */
	TWeakObjectPtr<AActor> SpawnedFinalActor;

	/** Descriptor describing this chunk's current grid coordinate, seed, role, and trail payload. */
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
	 * scatters all biome prop/foliage layers (respecting ExclusionZones), and populates any trail waypoints / Final Object.
	 */
	void RebuildChunk(
		const FChunkDescriptor& InDescriptor,
		const UShiftingBiomeConfig* InBiome,
		double ChunkSize,
		int32 GridResolution,
		float CurrentWorldTime);

	/** Clears all trail waypoints and optionally destroys the spawned Final Object without rebuilding terrain. */
	void ClearTrailContent(bool bDestroyFinalActor = true);

	/** Clears all prop instances, trail visuals, and hides this chunk when returned to the idle pool. */
	void DeactivateToPool();

	/** Returns the chunk's current descriptor. */
	UFUNCTION(BlueprintPure, Category = "Shifting World")
	const FChunkDescriptor& GetDescriptor() const { return CurrentDescriptor; }

	/** Returns mutable access to the descriptor. */
	FChunkDescriptor& GetMutableDescriptor() { return CurrentDescriptor; }

	/** Returns the spawned Final Object actor owned by this chunk, or nullptr if none. */
	UFUNCTION(BlueprintPure, Category = "Shifting World")
	AActor* GetSpawnedFinalActor() const { return SpawnedFinalActor.Get(); }

	/** Returns the world timestamp when this chunk was last built or shifted. */
	float GetLastRebuildTime() const { return LastRebuildTime; }

	/** Returns how many times this chunk actor has been rebuilt. */
	int32 GetRebuildCount() const { return RebuildCount; }

private:

	void EnsureTriangleCache(int32 GridResolution);
	void EnsureWaypointISMCount(int32 DesiredCount);
	void BuildTerrainMesh(const FChunkDescriptor& InDescriptor, const UShiftingBiomeConfig* InBiome, double ChunkSize, int32 GridResolution);
	void PopulatePropLayers(const FChunkDescriptor& InDescriptor, const UShiftingBiomeConfig* InBiome, double ChunkSize);
	void PopulateTrailContent(const FChunkDescriptor& InDescriptor, const UShiftingBiomeConfig* InBiome, double ChunkSize);
	AActor* SpawnFinalObjectActor(const FChunkDescriptor& InDescriptor, const UShiftingBiomeConfig* InBiome, double ChunkSize);
};
