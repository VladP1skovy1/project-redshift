#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CollectiblesComponent.generated.h"

class UCollectibleDefinition;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCollectibleAdded, const UCollectibleDefinition*, Collectible);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCollectiblesReset);

/**
 * Component attached to the player character that tracks all collected text collectibles.
 * Maintains an ordered, deduplicated list and notifies UI/audio listeners via delegates.
 */
UCLASS(ClassGroup = (Collectibles), meta = (BlueprintSpawnableComponent))
class EMPTY_API UCollectiblesComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UCollectiblesComponent();

	/** Broadcast whenever a new unique collectible is added (ideal hook for UI refresh and future notifications/audio). */
	UPROPERTY(BlueprintAssignable, Category = "Collectibles|Events")
	FOnCollectibleAdded OnCollectibleAdded;

	/** Broadcast after bulk state changes such as clearing or resetting collected entries. */
	UPROPERTY(BlueprintAssignable, Category = "Collectibles|Events")
	FOnCollectiblesReset OnCollectiblesReset;

protected:

	/** Optional collectibles unlocked automatically at BeginPlay (useful for starting notes or testing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Collectibles")
	TArray<TObjectPtr<const UCollectibleDefinition>> InitialCollectibles;

	/** Ordered list of unique collectibles discovered by this character. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Collectibles")
	TArray<TObjectPtr<const UCollectibleDefinition>> CollectedEntries;

	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	//~ End UActorComponent Interface

public:

	/**
	 * Attempts to add Definition to the player's collected entries.
	 * Returns true if newly collected, or false if Definition is null or was already collected.
	 */
	UFUNCTION(BlueprintCallable, Category = "Collectibles")
	bool TryCollect(const UCollectibleDefinition* Definition);

	/** Returns true if Definition has already been collected. */
	UFUNCTION(BlueprintPure, Category = "Collectibles")
	bool HasCollected(const UCollectibleDefinition* Definition) const;

	/** Returns true if any collected entry matches CollectibleId. */
	UFUNCTION(BlueprintPure, Category = "Collectibles")
	bool HasCollectedById(FName CollectibleId) const;

	/** Returns the number of collected entries. */
	UFUNCTION(BlueprintPure, Category = "Collectibles")
	int32 GetCollectedCount() const { return CollectedEntries.Num(); }

	/** Returns the collectible at Index, or nullptr if out of bounds. */
	UFUNCTION(BlueprintPure, Category = "Collectibles")
	const UCollectibleDefinition* GetCollectibleAt(int32 Index) const;

	/** Returns read-only access to all collected entries in collection order. */
	const TArray<TObjectPtr<const UCollectibleDefinition>>& GetCollectedEntries() const { return CollectedEntries; }

	/** Clears all collected entries and broadcasts OnCollectiblesReset. */
	UFUNCTION(BlueprintCallable, Category = "Collectibles")
	void ClearAll();

	/** Replaces collected entries from a saved session snapshot (preserving order and uniqueness) and broadcasts OnCollectiblesReset. */
	void RestoreCollectedSnapshot(const TArray<TObjectPtr<const UCollectibleDefinition>>& SavedEntries);
};
