#include "ShiftingWorld/Data/ShiftingBiomeConfig.h"

FPrimaryAssetId UShiftingBiomeConfig::GetPrimaryAssetId() const
{
	static const FPrimaryAssetType BiomeAssetType(TEXT("ShiftingBiomeConfig"));
	return FPrimaryAssetId(BiomeAssetType, GetFName());
}
