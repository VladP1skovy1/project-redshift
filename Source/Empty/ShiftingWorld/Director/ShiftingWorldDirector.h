#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ShiftingWorld/Data/ShiftingWorldTypes.h"
#include "ShiftingWorldDirector.generated.h"

/**
 * Brain of the shifting world that decides what FChunkDescriptor to assign to each grid coordinate
 * and which chunks are pinned/protected from shifting.
 *
 * Designed as the clean extension seam for future exclusive weighted trails & gaze-locked PoIs:
 * override or extend RequestChunkDescriptor / UpdateDirector / CanShiftChunk without modifying
 * AShiftingChunkActor or FShiftingTerrainSampler.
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

	/** Monotonic counter guaranteeing every chunk generation or behind-the-back shift receives a fresh unique seed. */
	int32 GenerationCounter = 0;

	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	//~ End UActorComponent Interface

public:

	/** Initializes the internal seed generator explicitly (useful for tests or deterministic replays). */
	UFUNCTION(BlueprintCallable, Category = "Shifting World|Director")
	void InitializeSeed(int32 Seed);

	/**
	 * Produces a fresh FChunkDescriptor for GridCoord.
	 * Every call issues a brand-new seed so recycled or behind-the-back shifted chunks always transform.
	 */
	virtual FChunkDescriptor RequestChunkDescriptor(
		const FIntPoint& GridCoord,
		const FIntPoint& PlayerChunk,
		const FVector& CameraForward2D);

	/** Returns true if the behind-the-back shifter is allowed to mutate Descriptor. */
	virtual bool CanShiftChunk(const FChunkDescriptor& Descriptor) const;

	/** Called when a chunk leaves the active ring and is returned to the pool. */
	virtual void NotifyChunkUnloaded(const FChunkDescriptor& Descriptor);

	/**
	 * Per-frame hook for future gaze-locked trail tracking & weighted PoI scheduling.
	 * Future implementation tracks whether the player still sees the active trail and dissolves it on lost sight.
	 */
	virtual void UpdateDirector(float DeltaTime, const FVector& PlayerLocation, const FVector& CameraForward);

protected:

	/** Returns the next unique non-zero seed for chunk prop generation. */
	int32 AllocateNextSeed();
};
