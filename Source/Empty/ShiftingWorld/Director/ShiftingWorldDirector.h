#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ShiftingWorld/Data/ShiftingWorldTypes.h"
#include "ShiftingWorld/Generation/ShiftingTrailPathGenerator.h"
#include "ShiftingWorldDirector.generated.h"

class UShiftingTrailDefinition;

/**
 * Brain of the shifting world that decides what FChunkDescriptor to assign to each grid coordinate
 * and manages exclusive weighted trails (behind-player & ahead-of-player spawning, progress tracking,
 * unvisited-chunk dissolution, and single-completion tracking).
 */
UCLASS(ClassGroup = (ShiftingWorld), meta = (BlueprintSpawnableComponent))
class EMPTY_API UShiftingWorldDirector : public UActorComponent
{
	GENERATED_BODY()

public:

	UShiftingWorldDirector();

protected:

	/** When true, initializes the shifting seed counter randomly at BeginPlay so every session feels fresh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Director")
	bool bUseRandomInitialSeed = true;

	/** Deterministic starting seed used when bUseRandomInitialSeed is false. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Director", meta = (EditCondition = "!bUseRandomInitialSeed"))
	int32 FixedInitialSeed = 1001;

	/** Master toggle enabling procedural object trails in this level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Trails")
	bool bEnableTrails = true;

	/** Pool of designer-authored trails that can randomly appear (strictly one active at a time; completed trails never reappear). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Trails")
	TArray<TObjectPtr<UShiftingTrailDefinition>> AvailableTrails;

	/** Allow trails to spawn behind the player's back in the fog (so turning around reveals them). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Trails|Spawning")
	bool bAllowBehindPlayerTrailSpawn = true;

	/** Probability [0..1] of spawning a trail behind the player when they turn around or behind-back shifts occur. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Trails|Spawning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BehindTrailSpawnChance = 0.25f;

	/** Distance (in cm) behind the player where a behind-the-back trail begins (keep safely inside the fog wall). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Trails|Spawning", meta = (ClampMin = "800.0"))
	float BehindTrailStartDistance = 2800.0f;

	/** Minimum camera turn angle (in degrees) before rolling another turn-around behind-player trail spawn chance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Trails|Spawning", meta = (ClampMin = "20.0", ClampMax = "180.0"))
	float TurnAroundAngleThreshold = 60.0f;

	/** Also allow trails to occasionally appear ahead of the player in newly streaming forward fog. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Trails|Spawning")
	bool bAllowAheadTrailSpawn = true;

	/** Probability [0..1] of spawning a trail ahead in the unexplored fog when entering a new chunk. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Trails|Spawning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AheadTrailSpawnChance = 0.12f;

	/** Cooldown (in seconds) after a trail dissolves or completes before another trail can spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Trails|Spawning", meta = (ClampMin = "0.0"))
	float TrailSpawnCooldown = 8.0f;

	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	//~ End UActorComponent Interface

public:

	/** Initializes the internal seed generator explicitly (useful for tests or deterministic replays). */
	UFUNCTION(BlueprintCallable, Category = "Shifting World|Director")
	void InitializeSeed(int32 Seed);

	/** Configures the available trails list programmatically (useful for automation tests or dynamic level setup). */
	void SetAvailableTrails(const TArray<TObjectPtr<UShiftingTrailDefinition>>& InTrails);

	/** Produces a fresh FChunkDescriptor for GridCoord, attaching active trail waypoints/goal & exclusions if applicable. */
	virtual FChunkDescriptor RequestChunkDescriptor(
		const FIntPoint& GridCoord,
		const FIntPoint& PlayerChunk,
		const FVector& CameraForward2D,
		double ChunkSize,
		const FShiftingNoiseConfig& BiomeNoise);

	/** Returns true if the behind-the-back shifter is allowed to mutate Descriptor. */
	virtual bool CanShiftChunk(const FChunkDescriptor& Descriptor) const;

	/** Updates trail progress (FurthestVisitedChunkIndex) and tracks player turn-around angle. */
	virtual void UpdateDirector(
		float DeltaTime,
		const FVector& PlayerLocation,
		const FVector& CameraForward2D,
		const FIntPoint& PlayerChunk);

	/** Returns true if the player has turned enough since the last check to warrant a behind-player trail roll (and consumes the flag). */
	bool ConsumePendingTurnAroundRoll();

	/**
	 * Attempts to spawn a new exclusive trail behind the player's back in the fog.
	 * Returns true if a trail was created, populating OutTrailCoords with its ordered chunk coordinates.
	 */
	bool TrySpawnTrailBehindPlayer(
		const FVector& PlayerLocation,
		const FVector& CameraForward2D,
		const FIntPoint& PlayerChunk,
		double ChunkSize,
		float CurrentWorldTime,
		TArray<FIntPoint>& OutTrailCoords,
		bool bForceSpawn = false);

	/**
	 * Attempts to spawn a new exclusive trail ahead of the player in unexplored forward fog.
	 * Returns true if a trail was created.
	 */
	bool TrySpawnTrailAheadOfPlayer(
		const FVector& PlayerLocation,
		const FVector& CameraForward2D,
		int32 ActiveGridRadius,
		double ChunkSize,
		float CurrentWorldTime,
		bool bForceSpawn = false);

	/** Registers the Final Object actor once spawned by the chunk owning FinalObjectChunkCoord. */
	void RegisterSpawnedFinalActor(AActor* FinalActor);

	/**
	 * Called by AShiftingWorldManager right before a chunk shifts behind the player's back.
	 * If Coord is an UNVISITED trail chunk, dissolves the entire active trail and returns true (populating OutAffectedCoords).
	 */
	bool NotifyChunkShiftingBehindPlayer(
		const FIntPoint& Coord,
		float CurrentWorldTime,
		TArray<FIntPoint>& OutDissolvedTrailCoords);

	/**
	 * Called when a chunk scrolls out of the active grid.
	 * If Coord was a loaded UNVISITED trail chunk, dissolves the entire active trail and returns true (populating OutDissolvedTrailCoords).
	 */
	bool NotifyChunkUnloaded(
		const FChunkDescriptor& Descriptor,
		float CurrentWorldTime,
		TArray<FIntPoint>& OutDissolvedTrailCoords);

	/**
	 * Called whenever the player interacts with any world actor via UInteractionComponent.
	 * If TargetActor is the active trail's Final Object, marks that trail permanently completed so it never reappears.
	 */
	bool HandlePlayerInteractedWithActor(AActor* TargetActor, float CurrentWorldTime);

	/** Forces immediate dissolution of the currently active trail, returning all its chunk coordinates. */
	void DissolveActiveTrail(float CurrentWorldTime, TArray<FIntPoint>& OutDissolvedTrailCoords);

	/** Returns true if a trail is currently active in the world. */
	UFUNCTION(BlueprintPure, Category = "Shifting World|Trails")
	bool HasActiveTrail() const { return bHasActiveTrail; }

	/** Returns true if TrailId has already been completed by interacting with its Final Object. */
	UFUNCTION(BlueprintPure, Category = "Shifting World|Trails")
	bool IsTrailCompleted(FName TrailId) const { return CompletedTrailIds.Contains(TrailId); }

	/** Returns read-only access to the active trail layout (valid only when HasActiveTrail() is true). */
	const FGeneratedTrailLayout& GetActiveTrailLayout() const { return ActiveTrailLayout; }

	/** Returns the highest chunk index along the active trail visited by the player (-1 if not yet entered). */
	int32 GetFurthestVisitedTrailChunkIndex() const { return FurthestVisitedChunkIndex; }

protected:

	/** Returns the next unique non-zero seed for chunk generation. */
	int32 AllocateNextSeed();

	/** Picks an uncompleted valid trail from AvailableTrails using SpawnWeight. */
	const UShiftingTrailDefinition* SelectRandomUncompletedTrail();

	/** Returns true if Coord belongs to the active trail and has NOT yet been passed by the player. */
	bool IsUnvisitedTrailChunk(const FIntPoint& Coord) const;

	int32 GenerationCounter = 0;
	FRandomStream DirectorRandom;

	bool bHasActiveTrail = false;
	FGeneratedTrailLayout ActiveTrailLayout;
	int32 FurthestVisitedChunkIndex = INDEX_NONE;
	TSet<FIntPoint> LoadedTrailChunks;
	TWeakObjectPtr<AActor> ActiveFinalActor;

	TSet<FName> CompletedTrailIds;
	float NextAllowedTrailSpawnTime = 0.0f;

	FVector LastTurnReferenceForward2D = FVector::ZeroVector;
	bool bPendingTurnAroundRoll = false;
};
