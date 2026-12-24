#include "Crafting/CraftingRecipe.h"
#include "Inventory/Data/ItemDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "CraftingRecipe"

FText UCraftingRecipe::GetEffectiveDisplayName() const
{
	if (!DisplayName.IsEmpty())
	{
		return DisplayName;
	}

	if (OutputItem)
	{
		return OutputItem->GetEffectiveDisplayName();
	}

	return FText::FromString(GetName());
}

bool UCraftingRecipe::IsRecipeValid() const
{
	if (!OutputItem || OutputQuantity <= 0 || Ingredients.IsEmpty() || ArrowSequence.IsEmpty())
	{
		return false;
	}

	for (const FCraftIngredient& Ingredient : Ingredients)
	{
		if (!Ingredient.Item || Ingredient.Quantity <= 0)
		{
			return false;
		}
	}

	return true;
}

#if WITH_EDITOR
EDataValidationResult UCraftingRecipe::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!OutputItem)
	{
		Context.AddError(LOCTEXT("NoOutput", "Recipe has no Output Item."));
		Result = EDataValidationResult::Invalid;
	}

	if (Ingredients.IsEmpty())
	{
		Context.AddError(LOCTEXT("NoIngredients", "Recipe has no Ingredients."));
		Result = EDataValidationResult::Invalid;
	}

	for (int32 Index = 0; Index < Ingredients.Num(); ++Index)
	{
		if (!Ingredients[Index].Item)
		{
			Context.AddError(FText::Format(LOCTEXT("EmptyIngredient", "Ingredient {0} has no Item."), Index));
			Result = EDataValidationResult::Invalid;
		}
	}

	if (ArrowSequence.IsEmpty())
	{
		Context.AddError(LOCTEXT("NoArrows", "Recipe has no Arrow Sequence."));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
