#include "ShiftingWorld/Data/ShiftingTrailDefinition.h"

bool UShiftingTrailDefinition::IsValidTrail() const
{
	bool bHasValidMesh = false;
	const int32 UsableCount = GetUsableWaypointMeshCount();
	for (int32 i = 0; i < UsableCount; ++i)
	{
		if (WaypointMeshes[i].Mesh != nullptr)
		{
			bHasValidMesh = true;
			break;
		}
	}

	if (!bHasValidMesh)
	{
		return false;
	}

	switch (FinalObjectType)
	{
	case ETrailFinalObjectType::Collectible:
		return FinalCollectibleDefinition != nullptr;

	case ETrailFinalObjectType::InventoryItem:
		return FinalInventoryItem.IsValid();

	case ETrailFinalObjectType::CustomActor:
		return FinalActorClass != nullptr;

	default:
		return false;
	}
}

FPrimaryAssetId UShiftingTrailDefinition::GetPrimaryAssetId() const
{
	static const FPrimaryAssetType TrailAssetType(TEXT("ShiftingTrailDefinition"));
	return FPrimaryAssetId(TrailAssetType, GetEffectiveTrailId());
}
