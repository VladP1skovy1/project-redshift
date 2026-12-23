#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Crafting/CraftingTypes.h"
#include "CraftingRecipe.generated.h"

class UItemDefinition;

UCLASS(BlueprintType, Const)
class EMPTY_API UCraftingRecipe : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recipe")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recipe")
	TArray<FCraftIngredient> Ingredients;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recipe")
	TObjectPtr<const UItemDefinition> OutputItem = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recipe", meta = (ClampMin = "1"))
	int32 OutputQuantity = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recipe")
	TArray<ECraftArrow> ArrowSequence;

	UFUNCTION(BlueprintPure, Category = "Recipe")
	FText GetEffectiveDisplayName() const;

	UFUNCTION(BlueprintPure, Category = "Recipe")
	bool IsRecipeValid() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
