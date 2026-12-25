#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShiftingWorldManager.generated.h"

class AShiftingChunkActor;
class UInteractionComponent;
class UShiftingBiomeConfig;
class UShiftingWorldDirector;

/**
 * Level manager orchestrating the pooled shifting landscape around the player.
 * Streams new chunks ahead, recycles chunks behind, silently shifts unobserved chunks
 * behind the player's back in the fog, and coordinates exclusive procedural trails with UShiftingWorldDirector.
 */
UCLASS(Blueprintable)
class EMPTY_API AShiftingWorldManager : public AActor
{
	GENERATED_BODY()

public:

	AShiftingWorldManager();

protected:

	/** Director deciding chunk descriptors, seeds, and exclusive weighted trails / PoIs. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UShiftingWorldDirector> WorldDirector;

	/** Biome asset defining ground material, noise hills, and grass/tree/rock prop layers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World")
	TObjectPtr<UShiftingBiomeConfig> BiomeConfig;

	/** Chunk actor class spawned into the pool (defaults to AShiftingChunkActor). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World")
	TSubclassOf<AShiftingChunkActor> ChunkActorClass;

	/** Side length (in cm) of each square terrain chunk (3000 = 30m x 30m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Grid", meta = (ClampMin = "500.0", ClampMax = "20000.0"))
	float ChunkSize = 3000.0f;

	/** Half-extent of the active chunk square around the player (3 => 7x7 = 49 active chunks). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Grid", meta = (ClampMin = "1", ClampMax = "5"))
	int32 ActiveGridRadius = 2;

	/** Number of terrain quads per chunk side (higher = smoother hills, slightly more mesh cost). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Grid", meta = (ClampMin = "4", ClampMax = "64"))
	int32 MeshGridResolution = 24;

	/** Maximum number of chunks rebuilt per frame during runtime streaming/shifting to avoid frame hitches. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Grid", meta = (ClampMin = "1", ClampMax = "8"))
	int32 MaxChunksRebuiltPerFrame = 1;

	/** When true, snaps the player pawn safely onto the generated terrain surface on BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Grid")
	bool bSnapPlayerToTerrainOnStart = true;

	/** When true, unobserved chunks behind the player inside the active grid also silently shift to new seeds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Shifting")
	bool bEnableBehindPlayerShifting = true;

	/** How often (in seconds) the manager scans for chunks safely behind the player to shift. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Shifting", meta = (ClampMin = "0.05"))
	float ShiftCheckInterval = 0.25f;

	/**
	 * Minimum 2D distance (in cm) from the player to the NEAREST edge/corner of a chunk before it may shift.
	 * Applies ONLY to behind-the-back shifting.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Shifting", meta = (ClampMin = "500.0"))
	float MinShiftDistance = 3400.0f;

	/**
	 * Maximum horizontal dot product between CameraForward and every chunk corner before shifting is allowed.
	 * Negative values guarantee all 4 corners are strictly behind the player's view cone (e.g., -0.25 => >104 deg).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Shifting", meta = (ClampMin = "-1.0", ClampMax = "0.5"))
	float MaxBehindDot = -0.25f;

	/** Minimum seconds before the same chunk can be shifted behind the player's back again. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shifting World|Shifting", meta = (ClampMin = "0.5"))
	float ChunkShiftCooldown = 6.0f;

	/** Draws color-coded debug outlines of active chunks and the active trail curve in PIE. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shifting World|Debug")
	bool bDrawDebugGrid = false;

	//~ Begin AActor Interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;
	//~ End AActor Interface

public:

	/** Returns the director component controlling chunk roles and exclusive trails. */
	UFUNCTION(BlueprintPure, Category = "Shifting World")
	UShiftingWorldDirector* GetWorldDirector() const { return WorldDirector; }

	/**
	 * Pure geometric safety check used by behind-the-back shifting:
	 * Returns true only if the closest point of the chunk AABB is >= MinShiftDist from PlayerLocation
	 * AND all 4 corners lie strictly behind CameraForward2D (Dot < MaxBehindDot).
	 */
	static bool IsChunkSafelyBehindPlayer(
		const FIntPoint& ChunkCoord,
		double InChunkSize,
		const FVector& PlayerLocation,
		const FVector& CameraForward2D,
		float InMinShiftDistance,
		float InMaxBehindDot);

private:

	struct FPendingChunkBuild
	{
		FIntPoint Coord = FIntPoint::ZeroValue;
		bool bIsBehindPlayerShift = false;
	};

	bool GetPlayerViewState(FVector& OutLocation, FVector& OutCameraForward2D, APawn*& OutPawn) const;
	void EnsureInteractionBinding(APawn* PlayerPawn);
	void UnbindInteractionComponent();

	void InitializeChunkPoolAndInitialGrid();
	void ReconcileActiveGrid(const FIntPoint& PlayerChunk, const FVector& PlayerLocation, const FVector& CameraForward2D);
	void TryQueueBehindPlayerShift(const FIntPoint& PlayerChunk, const FVector& PlayerLocation, const FVector& CameraForward2D);
	void TryRollBehindPlayerTrail(const FIntPoint& PlayerChunk, const FVector& PlayerLocation, const FVector& CameraForward2D);
	void ProcessPendingRebuilds(const FIntPoint& PlayerChunk, const FVector& CameraForward2D);
	void ClearTrailVisualsOnCoords(const TArray<FIntPoint>& Coords);
	void EnqueueChunkBuild(const FIntPoint& Coord, bool bIsBehindShift);
	void DrawDebugChunks(const FIntPoint& PlayerChunk) const;

	UFUNCTION()
	void HandlePlayerInteractedWithActor(AActor* Interactor, AActor* TargetActor);

	UPROPERTY(Transient)
	TMap<FIntPoint, TObjectPtr<AShiftingChunkActor>> ActiveChunks;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AShiftingChunkActor>> FreeChunkPool;

	TArray<FPendingChunkBuild> PendingBuildQueue;
	TSet<FIntPoint> PendingBuildSet;

	TWeakObjectPtr<UInteractionComponent> BoundInteractionComponent;

	FIntPoint CurrentPlayerChunk = FIntPoint(INT32_MAX, INT32_MAX);
	float TimeSinceLastShiftScan = 0.0f;
	bool bIsInitialized = false;
};
