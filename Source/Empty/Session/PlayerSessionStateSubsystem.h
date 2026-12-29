#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Session/SessionStateTypes.h"
#include "PlayerSessionStateSubsystem.generated.h"

class UWorld;

/**
 * Session-scoped persistence subsystem living on UGameInstance.
 * Preserves player inventory, text collectibles, shooter health/weapons/ammo, and completed shifting-world
 * trails across OpenLevel transitions, and resets automatically when the game ends or PIE restarts.
 */
UCLASS()
class EMPTY_API UPlayerSessionStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** Convenience accessor resolving this subsystem from any world-context object. */
	static UPlayerSessionStateSubsystem* Get(const UObject* WorldContextObject);

	//~ Begin USubsystem Interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	//~ End USubsystem Interface

	/**
	 * Captures current state from PlayerActor (inventory, collectibles, shooter HP/ammo/weapon, optional HealthComponent)
	 * and marks a pending restore for the next spawned player character.
	 */
	UFUNCTION(BlueprintCallable, Category = "Session")
	void SaveStateFromActor(AActor* PlayerActor);

	/**
	 * Restores the saved snapshot onto PlayerActor if one is available.
	 * When bConsumePendingRestore is true, clears the pending-restore flag so subsequent respawns in the same level
	 * do not revert to stale level-entry state.
	 */
	UFUNCTION(BlueprintCallable, Category = "Session")
	bool RestoreStateToActor(AActor* PlayerActor, bool bConsumePendingRestore = true);

	/** Returns true if a snapshot was saved and is awaiting restoration on the next possessed player character. */
	UFUNCTION(BlueprintPure, Category = "Session")
	bool HasPendingPlayerRestore() const { return bHasPendingPlayerRestore; }

	/** Returns true if any player snapshot data has been captured during this session. */
	UFUNCTION(BlueprintPure, Category = "Session")
	bool HasSavedSnapshot() const;

	/**
	 * Optionally saves PlayerActor's state (or Player 0's pawn if null), closes open player menus,
	 * stores an optional arrival spawn override, and transitions to TargetLevel via OpenLevelBySoftObjectPtr.
	 */
	UFUNCTION(BlueprintCallable, Category = "Session")
	bool TravelToLevel(
		const TSoftObjectPtr<UWorld>& TargetLevel,
		AActor* PlayerActor = nullptr,
		bool bSavePlayerState = true,
		const FLevelTravelSpawnOverride& SpawnOverride = FLevelTravelSpawnOverride());

	// -------------------------------------------------------------------------
	// Destination Spawn Override
	// -------------------------------------------------------------------------

	/** Queues an arrival location or PlayerStartTag override for the next level load. */
	UFUNCTION(BlueprintCallable, Category = "Session|Spawn")
	void SetPendingSpawnOverride(const FLevelTravelSpawnOverride& InSpawnOverride);

	/** Returns true if a destination spawn override is queued for the incoming player. */
	UFUNCTION(BlueprintPure, Category = "Session|Spawn")
	bool HasPendingSpawnOverride() const { return bHasPendingSpawnOverride && PendingSpawnOverride.HasOverride(); }

	/**
	 * If a PlayerStartTag override is pending (and bUseCustomLocation is false), locates the matching
	 * APlayerStart in World and optionally consumes the pending override. Used by GameMode::ChoosePlayerStart.
	 */
	AActor* FindPendingTaggedPlayerStart(UWorld* World, bool bConsume = true);

	/**
	 * Applies any pending custom location/rotation (or fallback PlayerStartTag) override to PlayerActor.
	 * Returns true if PlayerActor was moved.
	 */
	UFUNCTION(BlueprintCallable, Category = "Session|Spawn")
	bool ApplyPendingSpawnOverrideToActor(AActor* PlayerActor, bool bConsume = true);

	// -------------------------------------------------------------------------
	// Shifting World Trail Completion Persistence
	// -------------------------------------------------------------------------

	/** Records TrailId as completed for the remainder of this game session. */
	UFUNCTION(BlueprintCallable, Category = "Session|ShiftingWorld")
	void MarkTrailCompleted(FName TrailId);

	/** Returns true if TrailId was completed during this game session. */
	UFUNCTION(BlueprintPure, Category = "Session|ShiftingWorld")
	bool IsTrailCompleted(FName TrailId) const;

	/** Copies all session-completed trail IDs into OutCompletedTrailIds. */
	void SyncCompletedTrailsToSet(TSet<FName>& OutCompletedTrailIds) const;

	/** Returns read-only access to all session-completed trail IDs. */
	const TSet<FName>& GetCompletedTrailIds() const { return CompletedTrailIds; }

	/** Clears all saved player and world state (useful for New Game buttons or automation tests). */
	UFUNCTION(BlueprintCallable, Category = "Session")
	void ClearSessionState();

	/** Read-only access to the current snapshot (useful for debugging and automation tests). */
	const FPlayerSessionSnapshot& GetSnapshot() const { return Snapshot; }

private:

	/** Saved player state carried across level transitions (UPROPERTY-tracked for GC safety). */
	UPROPERTY()
	FPlayerSessionSnapshot Snapshot;

	/** True after SaveStateFromActor until the destination level's player character restores it. */
	bool bHasPendingPlayerRestore = false;

	/** Completed shifting-world trail IDs remembered across the entire game session. */
	UPROPERTY()
	TSet<FName> CompletedTrailIds;

	/** Optional spawn location / PlayerStartTag override queued for the next level load. */
	UPROPERTY()
	FLevelTravelSpawnOverride PendingSpawnOverride;

	/** True when PendingSpawnOverride is armed for the next possessed player in the destination level. */
	bool bHasPendingSpawnOverride = false;
};
