#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ShiftingWorld/Data/ShiftingWorldTypes.h"
#include "ShiftingBiomeConfig.generated.h"

class UMaterialInterface;

/**
 * Designer-tunable biome data asset controlling terrain noise, ground material,
 * and all GPU-instanced grass, tree, rock, and prop layers in the shifting landscape.
 */
UCLASS(BlueprintType, Const)
class EMPTY_API UShiftingBiomeConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	/** Material applied to every procedural terrain chunk mesh. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Biome|Terrain")
	TObjectPtr<UMaterialInterface> GroundMaterial = nullptr;

	/** World-space size (in cm) of one 0..1 UV tile on the procedural ground mesh. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Biome|Terrain", meta = (ClampMin = "10.0"))
	float UVTileSize = 400.0f;

	/** Continuous 2D noise configuration producing seamless rolling hills across chunks. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Biome|Terrain")
	FShiftingNoiseConfig TerrainNoise;

	/** Foliage and prop layers scattered per chunk via HISM (grass clumps, trees, rocks, bushes, etc.). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Biome|Props")
	TArray<FShiftingPropLayer> PropLayers;

public:

	//~ Begin UObject Interface
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
	//~ End UObject Interface
};
