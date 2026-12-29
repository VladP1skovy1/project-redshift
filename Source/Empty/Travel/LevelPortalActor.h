#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/InteractableInterface.h"
#include "LevelPortalActor.generated.h"

class UStaticMeshComponent;
class UWorld;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnLevelPortalActivated,
	AActor*, Interactor,
	const TSoftObjectPtr<UWorld>&, DestinationLevel);

/**
 * Interactive 3D actor that transitions the player to another level upon interaction (E).
 * Works both when placed directly in a level and when spawned as a Shifting World trail's Final Object
 * (via ETrailFinalObjectType::CustomActor). Automatically saves session state before traveling.
 */
UCLASS(Blueprintable)
class EMPTY_API ALevelPortalActor : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:

	ALevelPortalActor();

	/** Broadcast right before initiating level travel (ideal hook for Blueprint audio/VFX). */
	UPROPERTY(BlueprintAssignable, Category = "Portal|Events")
	FOnLevelPortalActivated OnPortalActivated;

protected:

	/** Static mesh representing the portal in the world and receiving interaction traces. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/** Destination level to load when the player interacts with this portal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal")
	TSoftObjectPtr<UWorld> TargetLevel;

	/** Contextual prompt shown on the HUD when looking at this portal (e.g., "Enter Portal", "Travel to Volcanic Beach"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal")
	FText InteractionPrompt;

	/** When true, captures the player's inventory, collectibles, health, and weapons into UPlayerSessionStateSubsystem before loading TargetLevel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal")
	bool bSavePlayerStateBeforeTravel = true;

	/** Enables or disables interaction with this portal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal")
	bool bIsPortalEnabled = true;

	/** When true, teleports the player to TargetSpawnLocation in the destination level without moving any Player Start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal|Destination Spawn")
	bool bUseCustomSpawnLocation = false;

	/** Exact world coordinates (X, Y, Z) in TargetLevel where the player will arrive when bUseCustomSpawnLocation is enabled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal|Destination Spawn",
		meta = (EditCondition = "bUseCustomSpawnLocation", EditConditionHides))
	FVector TargetSpawnLocation = FVector::ZeroVector;

	/** When true, also rotates the player and camera to TargetSpawnRotation upon arrival. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal|Destination Spawn",
		meta = (EditCondition = "bUseCustomSpawnLocation", EditConditionHides))
	bool bOverrideSpawnRotation = false;

	/** Facing rotation applied to the player and camera when bUseCustomSpawnLocation and bOverrideSpawnRotation are enabled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal|Destination Spawn",
		meta = (EditCondition = "bUseCustomSpawnLocation && bOverrideSpawnRotation", EditConditionHides))
	FRotator TargetSpawnRotation = FRotator::ZeroRotator;

	/** Optional PlayerStartTag in TargetLevel to spawn at instead of the default Player Start (used when bUseCustomSpawnLocation is false). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Portal|Destination Spawn",
		meta = (EditCondition = "!bUseCustomSpawnLocation", EditConditionHides))
	FName TargetPlayerStartTag = NAME_None;

public:

	/** Enables or disables this portal at runtime. */
	UFUNCTION(BlueprintCallable, Category = "Portal")
	void SetPortalEnabled(bool bInEnabled) { bIsPortalEnabled = bInEnabled; }

	/** Returns true if this portal is currently enabled. */
	UFUNCTION(BlueprintPure, Category = "Portal")
	bool IsPortalEnabled() const { return bIsPortalEnabled; }

	/** Assigns a new destination level at runtime. */
	UFUNCTION(BlueprintCallable, Category = "Portal")
	void SetTargetLevel(TSoftObjectPtr<UWorld> InTargetLevel) { TargetLevel = InTargetLevel; }

	/** Returns the configured destination level asset. */
	UFUNCTION(BlueprintPure, Category = "Portal")
	const TSoftObjectPtr<UWorld>& GetTargetLevel() const { return TargetLevel; }

	/** Updates the contextual interaction prompt text. */
	UFUNCTION(BlueprintCallable, Category = "Portal")
	void SetInteractionPrompt(const FText& InPrompt) { InteractionPrompt = InPrompt; }

	//~ Begin IInteractableInterface
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	//~ End IInteractableInterface

private:

	/** Guards against double-triggering level travel in the same frame while the transition is queued. */
	bool bHasTriggeredTravel = false;
};
