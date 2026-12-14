// Lets trees painted with the Foliage tool be chopped: a painted tree becomes a harvestable actor when it is hit

#include "Harvesting/FoliageHarvestManager.h"
#include "Harvesting/HarvestableResource.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

AFoliageHarvestManager::AFoliageHarvestManager()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

const FFoliageHarvestRule* AFoliageHarvestManager::FindRule(const UStaticMesh* Mesh) const
{
	for (const FFoliageHarvestRule& Rule : Rules)
	{
		if (Mesh && Rule.FoliageMesh == Mesh && Rule.HarvestableClass)
		{
			return &Rule;
		}
	}

	return nullptr;
}

AHarvestableResource* AFoliageHarvestManager::TryConvertFoliageHit(const FHitResult& Hit)
{
	UInstancedStaticMeshComponent* Component = Cast<UInstancedStaticMeshComponent>(Hit.GetComponent());
	if (!Component || !Component->IsValidInstance(Hit.Item))
	{
		return nullptr;
	}

	UWorld* World = Component->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<AFoliageHarvestManager> It(World); It; ++It)
	{
		if (const FFoliageHarvestRule* Rule = It->FindRule(Component->GetStaticMesh()))
		{
			return It->ConvertInstance(*Rule, Component, Hit.Item);
		}
	}

	return nullptr;
}

AHarvestableResource* AFoliageHarvestManager::ConvertInstance(const FFoliageHarvestRule& Rule, UInstancedStaticMeshComponent* Component, int32 InstanceIndex)
{
	FTransform InstanceTransform;
	if (!Component->GetInstanceTransform(InstanceIndex, InstanceTransform, true))
	{
		return nullptr;
	}

	// deferred: the mesh and collision must be set before the components are registered
	AHarvestableResource* Harvestable = GetWorld()->SpawnActorDeferred<AHarvestableResource>(
		Rule.HarvestableClass, InstanceTransform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

	if (!Harvestable)
	{
		return nullptr;
	}

	Harvestable->InitFromFoliage(Rule.bUseFoliageMesh ? Component->GetStaticMesh() : nullptr, Component);
	UGameplayStatics::FinishSpawningActor(Harvestable, InstanceTransform);

	// the painted copy is replaced by the actor
	Component->RemoveInstance(InstanceIndex);

	return Harvestable;
}
