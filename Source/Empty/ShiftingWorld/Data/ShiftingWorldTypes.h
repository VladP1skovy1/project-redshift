#pragma once

#include "CoreMinimal.h"
#include "ShiftingWorldTypes.generated.h"

class UStaticMesh;

/** High-level role assigned to a chunk by UShiftingWorldDirector (wilderness now; trails & PoIs later). */
UENUM(BlueprintType)
enum class EChunkRole : uint8
{
	Wilderness		UMETA(DisplayName = "Wilderness"),
	Trail			UMETA(DisplayName = "Trail"),
	PointOfInterest	UMETA(DisplayName = "Point of Interest")
};

/** Continuous 2D FBM noise parameters controlling rolling hills across all chunks. */
USTRUCT(BlueprintType)
struct EMPTY_API FShiftingNoiseConfig
{
	GENERATED_BODY()

	/** Base spatial frequency in 1/cm (smaller values = wider, gentler hills). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain", meta = (ClampMin = "0.00001", ClampMax = "0.01"))
	float BaseFrequency = 0.00018f;

	/** Maximum vertical displacement (in cm) of the rolling hills. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain", meta = (ClampMin = "0.0"))
	float Amplitude = 320.0f;

	/** Number of layered Perlin octaves for detail. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain", meta = (ClampMin = "1", ClampMax = "6"))
	int32 Octaves = 3;

	/** Frequency multiplier per octave. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain", meta = (ClampMin = "1.0", ClampMax = "4.0"))
	float Lacunarity = 2.0f;

	/** Amplitude multiplier per octave. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float Persistence = 0.45f;

	/** Constant noise domain offset to avoid Perlin symmetry near world origin. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terrain")
	FVector2D NoiseOffset = FVector2D(1337.0, 4242.0);
};

/** Configuration for a single GPU-instanced foliage or prop layer scattered per chunk. */
USTRUCT(BlueprintType)
struct EMPTY_API FShiftingPropLayer
{
	GENERATED_BODY()

	/** Designer-friendly label (e.g., "GrassClumps", "PineTrees", "Boulders"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer")
	FName LayerName;

	/** Static mesh instanced by this layer's HISM component. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	/** Minimum number of instances attempted per chunk. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer|Density", meta = (ClampMin = "0"))
	int32 MinCountPerChunk = 0;

	/** Maximum number of instances attempted per chunk. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer|Density", meta = (ClampMin = "0"))
	int32 MaxCountPerChunk = 12;

	/** Uniform random scale range (X = Min, Y = Max). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer|Placement")
	FVector2D ScaleRange = FVector2D(0.85, 1.15);

	/** Maximum terrain slope (in degrees) on which instances of this layer may spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer|Placement", meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float MaxSlopeDegrees = 35.0f;

	/** Minimum horizontal spacing (in cm) between instances within this layer (0 disables spacing check for dense grass). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer|Placement", meta = (ClampMin = "0.0"))
	float MinSpacing = 120.0f;

	/** Vertical offset (in cm) applied at placement (e.g., -10 to embed rock/tree bases into slopes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer|Placement")
	float ZOffset = -5.0f;

	/** Margin from chunk edges (in cm) to avoid oversized trunks clipping awkwardly across shifting boundaries. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer|Placement", meta = (ClampMin = "0.0"))
	float EdgePadding = 100.0f;

	/** When true, aligns instance up-axis to the terrain normal (good for grass/rocks; keep false for upright trees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer|Placement")
	bool bAlignToTerrainNormal = false;

	/** When true, applies random yaw rotation (0..360 deg). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer|Placement")
	bool bRandomYaw = true;

	/** Whether instances generate blocking collision (disable for small grass tufts, enable for trees/boulders). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer|Rendering")
	bool bEnableCollision = true;

	/** Whether instances cast shadows (can be disabled for dense ground grass to save GPU cost). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer|Rendering")
	bool bCastShadows = true;

	/** Distance (in cm) where culling fade begins (match near thick fog opacity). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer|Rendering", meta = (ClampMin = "0"))
	int32 StartCullDistance = 3400;

	/** Distance (in cm) where instances are fully culled (0 = never cull). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prop Layer|Rendering", meta = (ClampMin = "0"))
	int32 EndCullDistance = 4200;
};

/**
 * Pure data blueprint describing what a single chunk should generate.
 * Produced by UShiftingWorldDirector and consumed by AShiftingChunkActor.
 */
USTRUCT(BlueprintType)
struct EMPTY_API FChunkDescriptor
{
	GENERATED_BODY()

	/** Integer chunk coordinate on the infinite 2D grid. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shifting World")
	FIntPoint GridCoord = FIntPoint::ZeroValue;

	/** Monotonic/unique seed controlling prop & foliage placement (fresh seed on every shift!). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shifting World")
	int32 Seed = 0;

	/** Semantic role of this chunk (Wilderness, Trail, or PointOfInterest). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shifting World")
	EChunkRole Role = EChunkRole::Wilderness;

	/** When true, the behind-the-back shifter will not mutate this chunk (used for player's current chunk and future pinned trails/PoIs). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shifting World")
	bool bIsPinned = false;

	/** When true, smoothly flattens the chunk interior toward FlattenTargetZ while keeping all 4 edges seamlessly stitched. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shifting World")
	bool bFlattenInterior = false;

	/** Target elevation (in cm) for the flattened interior when bFlattenInterior is true. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shifting World")
	float FlattenTargetZ = 0.0f;

	/** Edge blend width (in cm) over which interior flattening transitions back to the continuous border height. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shifting World", meta = (ClampMin = "100.0"))
	float FlattenBlendMargin = 600.0f;

	/** Optional identifier linking this chunk to a future exclusive weighted trail theme. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Shifting World")
	FName TrailThemeId = NAME_None;
};
