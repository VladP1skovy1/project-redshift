#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Inventory/Data/InventoryTypes.h"
#include "ShiftingTrailDefinition.generated.h"

class AActor;
class UCollectibleDefinition;
class UStaticMesh;

/** Selects how the trail's Final Object is configured and spawned. */
UENUM(BlueprintType)
enum class ETrailFinalObjectType : uint8
{
	/** Spawns AWorldCollectibleActor (or FinalActorClass subclass) configured with FinalCollectibleDefinition. */
	Collectible		UMETA(DisplayName = "Collectible"),
	/** Spawns AWorldItemActor (or FinalActorClass subclass) configured with FinalInventoryItem. */
	InventoryItem	UMETA(DisplayName = "Inventory Item"),
	/** Spawns any custom interactable Blueprint (e.g., level portal, shrine, storage chest). */
	CustomActor		UMETA(DisplayName = "Custom Interactable Actor")
};

/** Visual, placement, and collision settings for one waypoint marker mesh (1 to 5 per trail). */
USTRUCT(BlueprintType)
struct EMPTY_API FShiftingTrailWaypointMesh
{
	GENERATED_BODY()

	/** Static mesh placed along the trail path. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trail|Waypoint")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	/** Uniform random scale range (X = Min, Y = Max). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trail|Waypoint")
	FVector2D ScaleRange = FVector2D(0.9, 1.1);

	/** Vertical offset (in cm) relative to the terrain surface. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trail|Waypoint")
	float ZOffset = 0.0f;

	/** Tight clearance radius (in cm) keeping colliding terrain props (trees/rocks) from overlapping this marker. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trail|Waypoint", meta = (ClampMin = "20.0"))
	float ClearanceRadius = 110.0f;

	/** Aligns marker up-axis to terrain slope when true. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trail|Waypoint")
	bool bAlignToTerrainNormal = true;

	/** When true, rotates marker randomly 0..360 deg. When false, faces forward along the trail path. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trail|Waypoint")
	bool bRandomYaw = true;

	/** Whether this waypoint mesh blocks player/projectile collision. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trail|Waypoint")
	bool bEnableCollision = false;

	/** Whether this waypoint mesh casts shadows. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trail|Waypoint")
	bool bCastShadows = true;
};

/**
 * Designer-authored definition of a single ephemeral shifting-world trail leading to an interactive Final Object.
 * Add any number of these Data Assets to UShiftingWorldDirector::AvailableTrails.
 */
UCLASS(BlueprintType, Const)
class EMPTY_API UShiftingTrailDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	/** Maximum number of distinct waypoint meshes supported per trail definition. */
	static constexpr int32 MaxWaypointMeshes = 5;

	/** Unique stable ID used to remember completed trails so they never appear again. Defaults to asset name if None. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Identity")
	FName TrailId;

	/** Relative probability weight when randomly selecting among uncompleted trails. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Selection", meta = (ClampMin = "0.01"))
	float SpawnWeight = 1.0f;

	/** Total trail length range in cm (X = Min, Y = Max, e.g. 6000..14000 = 60m..140m). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Path")
	FVector2D TrailLengthRange = FVector2D(6000.0, 14000.0);

	/** Distance range in cm between consecutive waypoint markers (X = Min, Y = Max, e.g. 450..800 = 4.5m..8m). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Path")
	FVector2D WaypointSpacingRange = FVector2D(450.0, 800.0);

	/** Maximum heading bend (in degrees) applied at each waypoint step. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Path", meta = (ClampMin = "0.0", ClampMax = "60.0"))
	float MaxTurnAnglePerStep = 30.0f;

	/** Maximum cumulative heading deviation (in degrees) from the initial forward direction (< 85 ensures trail never turns back). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Path", meta = (ClampMin = "0.0", ClampMax = "80.0"))
	float MaxHeadingDeviation = 65.0f;

	/** 1 to 5 waypoint marker meshes chosen randomly along the trail path. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Waypoints")
	TArray<FShiftingTrailWaypointMesh> WaypointMeshes;

	/** Type of Final Object spawned at the end of this trail. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Final Object")
	ETrailFinalObjectType FinalObjectType = ETrailFinalObjectType::Collectible;

	/**
	 * Actor class spawned for the Final Object.
	 * Optional for Collectible/InventoryItem (defaults to AWorldCollectibleActor / AWorldItemActor if unset);
	 * required for CustomActor (e.g., a level-teleport portal or shrine Blueprint).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Final Object")
	TSubclassOf<AActor> FinalActorClass;

	/** Collectible data asset assigned when FinalObjectType == Collectible. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Final Object",
		meta = (EditCondition = "FinalObjectType == ETrailFinalObjectType::Collectible", EditConditionHides))
	TObjectPtr<const UCollectibleDefinition> FinalCollectibleDefinition = nullptr;

	/** Inventory item stack assigned when FinalObjectType == InventoryItem. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Final Object",
		meta = (EditCondition = "FinalObjectType == ETrailFinalObjectType::InventoryItem", EditConditionHides))
	FInventoryItem FinalInventoryItem;

	/** Vertical offset (in cm) applied to the Final Object above the terrain surface. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Final Object")
	float FinalObjectZOffset = 0.0f;

	/** When true, aligns the Final Object's up-axis to the terrain normal. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Final Object")
	bool bAlignFinalObjectToTerrain = false;

	/** Optional: clears trees, rocks, and grass within FinalClearingRadius around the Final Object (leave false for small pickups/notes). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Final Area")
	bool bClearPropsAroundFinal = false;

	/** Optional: smoothly flattens the interior of the Final Object's chunk while keeping borders seamless (leave false for small pickups/notes). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Final Area")
	bool bFlattenFinalArea = false;

	/** Clearing radius (in cm) around the Final Object when bClearPropsAroundFinal is enabled. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Final Area",
		meta = (ClampMin = "100.0", EditCondition = "bClearPropsAroundFinal", EditConditionHides))
	float FinalClearingRadius = 500.0f;

	/** Edge blend width (in cm) used when bFlattenFinalArea is enabled. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trail|Final Area",
		meta = (ClampMin = "200.0", EditCondition = "bFlattenFinalArea", EditConditionHides))
	float FinalFlattenBlendMargin = 600.0f;

public:

	/** Returns TrailId if configured, otherwise falls back to the asset FName. */
	UFUNCTION(BlueprintPure, Category = "Trail")
	FName GetEffectiveTrailId() const { return TrailId.IsNone() ? GetFName() : TrailId; }

	/** Returns the usable waypoint mesh count (clamped to MaxWaypointMeshes = 5). */
	UFUNCTION(BlueprintPure, Category = "Trail")
	int32 GetUsableWaypointMeshCount() const { return FMath::Min(WaypointMeshes.Num(), MaxWaypointMeshes); }

	/** Returns true if this trail has at least one valid waypoint mesh and a valid Final Object configuration. */
	UFUNCTION(BlueprintPure, Category = "Trail")
	bool IsValidTrail() const;

	//~ Begin UObject Interface
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
	//~ End UObject Interface
};
