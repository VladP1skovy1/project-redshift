// A world resource gathered with the right melee tool: trees (axe), later rocks (pickaxe)...

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShooterMeleeTarget.h"
#include "HarvestableResource.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class UPrimitiveComponent;
class UCapsuleComponent;
class UItemDefinition;
class UMaterialInterface;
class AWorldItemActor;

/**
 *  A resource node (tree, rock...) that is harvested with a melee tool.
 *  - only tools whose Harvest Tags contain Required Harvest Tag work (an axe with "Wood" for trees)
 *  - every hit puts a random amount of Resource Item straight into the player's inventory
 *  - after a random number of hits (Min/Max Hits) the node disappears
 *  - optional chop marks (decals) are left where it was hit
 *  Make a Blueprint child per resource (BP_Tree, later BP_Rock) and set the mesh there.
 */
UCLASS(Blueprintable)
class EMPTY_API AHarvestableResource : public AActor, public IShooterMeleeTarget
{
	GENERATED_BODY()

	/** Visual mesh (the tree), placed at the root = the base of the tree. Collision comes from the Trunk Collision capsule */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UStaticMeshComponent* Mesh;

	/** Simple collision the player bumps into and the axe hits. Resize it to fit the trunk */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCapsuleComponent* TrunkCollision;

protected:

	/** Tool needed to harvest this, must be in the weapon's Harvest Tags ("Wood" for trees) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Harvesting")
	FName RequiredHarvestTag = FName("Wood");

	/** Item given for each hit (e.g. DA_Wood) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Harvesting")
	TObjectPtr<UItemDefinition> ResourceItem;

	/** Minimum amount given per hit */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Harvesting", meta = (ClampMin = 0))
	int32 MinAmountPerHit = 15;

	/** Maximum amount given per hit */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Harvesting", meta = (ClampMin = 0))
	int32 MaxAmountPerHit = 20;

	/** Minimum number of hits needed to fully harvest this */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Harvesting", meta = (ClampMin = 1))
	int32 MinHits = 5;

	/** Maximum number of hits needed to fully harvest this (the actual number is picked randomly on BeginPlay) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Harvesting", meta = (ClampMin = 1))
	int32 MaxHits = 7;

	/** Decal material for the chop marks. Leave empty for no marks */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Harvesting|Chop Marks")
	TObjectPtr<UMaterialInterface> ChopMarkMaterial;

	/** Size of a chop mark decal (X = depth, Y/Z = width/height) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Harvesting|Chop Marks")
	FVector ChopMarkSize = FVector(8.0f, 10.0f, 4.0f);

	/** World item class used if the inventory is full and the rest has to be dropped on the ground */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Harvesting")
	TSubclassOf<AWorldItemActor> OverflowWorldItemClass;

	/** Use the mesh's own collision instead of the trunk capsule (no capsule fitting needed).
	 *  Turned on automatically for trees painted with the Foliage tool */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Harvesting|Collision")
	bool bUseMeshCollision = false;

	/** Hits left before this disappears */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Harvesting")
	int32 HitsRemaining = 0;

public:

	AHarvestableResource();

	/** Set up from a tree painted with the Foliage tool: same mesh, same collision. Call before FinishSpawning */
	void InitFromFoliage(UStaticMesh* FoliageMesh, const UPrimitiveComponent* FoliageComponent);

	UStaticMeshComponent* GetMeshComponent() const { return Mesh; }

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	/** Switches between mesh collision and the trunk capsule */
	void ApplyCollisionMode();

	/** Created from a painted foliage tree: collision was copied from it, keep it */
	bool bFromFoliage = false;

	//~Begin IShooterMeleeTarget interface
	virtual void ReceiveMeleeHit_Implementation(AShooterWeapon* Weapon, const FHitResult& Hit, float Damage, FName ToolType) override;
	//~End IShooterMeleeTarget interface

	/** Gives Amount of the resource to the inventory of Harvester. Drops what doesn't fit */
	void GiveResource(AActor* Harvester, int32 Amount, const FVector& DropLocation);

	/** Leaves a chop mark decal at the hit */
	void AddChopMark(const FHitResult& Hit);

	/** Called when fully harvested. Default: disappears */
	virtual void OnDepleted();

	/** Blueprint hook: a successful hit (sounds, wood chips) */
	UFUNCTION(BlueprintImplementableEvent, Category="Harvesting", meta = (DisplayName = "On Harvested"))
	void BP_OnHarvested(const FHitResult& Hit, int32 AmountGiven, int32 HitsLeft);

	/** Blueprint hook: hit with a tool that can't harvest this (e.g. "dull thud" sound) */
	UFUNCTION(BlueprintImplementableEvent, Category="Harvesting", meta = (DisplayName = "On Wrong Tool"))
	void BP_OnWrongTool(const FHitResult& Hit);

	/** Blueprint hook: the last hit. Called right before it disappears (e.g. spawn a falling tree later) */
	UFUNCTION(BlueprintImplementableEvent, Category="Harvesting", meta = (DisplayName = "On Depleted"))
	void BP_OnDepleted();
};
