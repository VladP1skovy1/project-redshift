// Lets trees painted with the Foliage tool be chopped: a painted tree becomes a harvestable actor when it is hit

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FoliageHarvestManager.generated.h"

class UStaticMesh;
class AHarvestableResource;
struct FHitResult;

/** Which painted mesh becomes which harvestable */
USTRUCT(BlueprintType)
struct EMPTY_API FFoliageHarvestRule
{
	GENERATED_BODY()

	/** Mesh painted with the Foliage tool (e.g. a spruce) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Foliage Harvest")
	TObjectPtr<UStaticMesh> FoliageMesh;

	/** Harvestable that replaces it when hit (e.g. BP_Tree) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Foliage Harvest")
	TSubclassOf<AHarvestableResource> HarvestableClass;

	/** Keep the painted mesh (otherwise the mesh from the harvestable Blueprint is shown) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Foliage Harvest")
	bool bUseFoliageMesh = true;
};

/**
 *  Place one on a level whose trees were painted with the Foliage tool and list the tree meshes.
 *  Painted trees stay cheap foliage until a melee weapon hits one: only that tree is then replaced
 *  by a harvestable actor (same mesh, transform and collision) and the hit is passed on to it.
 *  The level asset is not changed, trees stay paintable in the editor.
 */
UCLASS()
class EMPTY_API AFoliageHarvestManager : public AActor
{
	GENERATED_BODY()

public:

	AFoliageHarvestManager();

	/** Painted meshes that can be harvested */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Foliage Harvest")
	TArray<FFoliageHarvestRule> Rules;

	/**
	 *  If the hit is on a painted instance of a listed mesh, replaces that instance with a harvestable and returns it.
	 *  Returns null for anything else (characters, walls, unlisted foliage, no manager on the level).
	 */
	static AHarvestableResource* TryConvertFoliageHit(const FHitResult& Hit);

protected:

	const FFoliageHarvestRule* FindRule(const UStaticMesh* Mesh) const;

	AHarvestableResource* ConvertInstance(const FFoliageHarvestRule& Rule, class UInstancedStaticMeshComponent* Component, int32 InstanceIndex);
};
