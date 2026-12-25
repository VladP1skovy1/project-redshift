#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/InteractableInterface.h"
#include "WorldCollectibleActor.generated.h"

class UCollectibleDefinition;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnWorldCollectibleCollected,
	AActor*, Interactor,
	const UCollectibleDefinition*, Collectible);

/**
 * 3D world actor representing a text collectible (note, journal, plaque, terminal).
 * Implements IInteractableInterface so the existing UInteractionComponent handles targeting and pickup.
 */
UCLASS(Blueprintable)
class EMPTY_API AWorldCollectibleActor : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:

	AWorldCollectibleActor();

	/** Broadcast whenever an actor interacts with and collects/examines this collectible (ideal for audio/VFX). */
	UPROPERTY(BlueprintAssignable, Category = "Collectible|Events")
	FOnWorldCollectibleCollected OnCollected;

protected:

	/** Static mesh displaying the collectible in the world and receiving interaction traces. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/** Data asset defining the title, content text, metadata text, and default mesh for this collectible. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Collectible")
	TObjectPtr<const UCollectibleDefinition> CollectibleDefinition = nullptr;

	/** When true, destroys this 3D actor after pickup. Set false for permanent world objects (plaques, signs, terminals). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Collectible")
	bool bDestroyOnCollect = true;

	/** When true, immediately opens the collectibles menu focused on this entry upon collection. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Collectible")
	bool bOpenMenuOnCollect = false;

	/** When true, preserves whatever static mesh is manually assigned on MeshComponent instead of syncing from CollectibleDefinition->WorldMesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Collectible")
	bool bOverrideWorldMesh = false;

	//~ Begin AActor Interface
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	//~ End AActor Interface

public:

	/** Assigns InDefinition dynamically (e.g., when spawned as a trail goal) and refreshes visuals. */
	UFUNCTION(BlueprintCallable, Category = "Collectible")
	void InitializeCollectible(const UCollectibleDefinition* InDefinition);

	/** Syncs MeshComponent's static mesh from CollectibleDefinition->WorldMesh unless bOverrideWorldMesh is enabled. */
	UFUNCTION(BlueprintCallable, Category = "Collectible")
	void RefreshVisuals();

	/** Returns the collectible definition assigned to this actor. */
	UFUNCTION(BlueprintPure, Category = "Collectible")
	const UCollectibleDefinition* GetCollectibleDefinition() const { return CollectibleDefinition; }

	//~ Begin IInteractableInterface
	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;
	//~ End IInteractableInterface
};
