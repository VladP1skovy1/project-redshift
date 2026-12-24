#pragma once

#include "CoreMinimal.h"
#include "CraftingTypes.generated.h"

class UItemDefinition;

UENUM(BlueprintType)
enum class ECraftArrow : uint8
{
	Up		UMETA(DisplayName = "Up"),
	Down	UMETA(DisplayName = "Down"),
	Left	UMETA(DisplayName = "Left"),
	Right	UMETA(DisplayName = "Right")
};

USTRUCT(BlueprintType)
struct EMPTY_API FCraftIngredient
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crafting")
	TObjectPtr<const UItemDefinition> Item = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crafting", meta = (ClampMin = "1"))
	int32 Quantity = 1;
};
