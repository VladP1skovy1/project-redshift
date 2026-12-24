#include "Collectibles/Data/CollectibleDefinition.h"

FText UCollectibleDefinition::GetEffectiveDisplayName() const
{
	if (!DisplayName.IsEmpty())
	{
		return DisplayName;
	}

	return FText::FromName(GetEffectiveCollectibleId());
}

FPrimaryAssetId UCollectibleDefinition::GetPrimaryAssetId() const
{
	static const FPrimaryAssetType CollectibleAssetType(TEXT("CollectibleDefinition"));
	return FPrimaryAssetId(CollectibleAssetType, GetEffectiveCollectibleId());
}
