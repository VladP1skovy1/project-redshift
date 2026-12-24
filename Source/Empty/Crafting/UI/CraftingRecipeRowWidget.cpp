#include "Crafting/UI/CraftingRecipeRowWidget.h"
#include "Crafting/UI/CraftingIngredientWidget.h"
#include "Crafting/CraftingRecipe.h"
#include "Crafting/CraftingLibrary.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Inventory/Data/ItemDefinition.h"

void UCraftingRecipeRowWidget::NativeConstruct()
{
	Super::NativeConstruct();

	SetVisibility(ESlateVisibility::Visible);
	ApplyVisualState();
}

void UCraftingRecipeRowWidget::InitRow(UCraftingRecipe* InRecipe, int32 InRowIndex)
{
	Recipe = InRecipe;
	RowIndex = InRowIndex;
	bHighlighted = false;

	const UItemDefinition* Output = Recipe ? Recipe->OutputItem.Get() : nullptr;

	if (OutputIcon)
	{
		if (Output && Output->Icon)
		{
			OutputIcon->SetBrushFromTexture(Output->Icon, false);
			OutputIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			OutputIcon->SetVisibility(ESlateVisibility::Hidden);
		}
	}

	if (OutputCountText)
	{
		const int32 Quantity = Recipe ? Recipe->OutputQuantity : 0;
		OutputCountText->SetText(Quantity > 1 ? FText::Format(NSLOCTEXT("Crafting", "OutputCount", "x{0}"), Quantity) : FText::GetEmpty());
	}

	if (OutputNameText)
	{
		OutputNameText->SetText(Recipe ? Recipe->GetEffectiveDisplayName() : FText::GetEmpty());
	}

	BuildIngredients();
}

void UCraftingRecipeRowWidget::BuildIngredients()
{
	IngredientWidgets.Reset();

	if (!IngredientsBox)
	{
		return;
	}

	IngredientsBox->ClearChildren();

	if (!Recipe || !IngredientWidgetClass)
	{
		return;
	}

	for (int32 Index = 0; Index < Recipe->Ingredients.Num(); ++Index)
	{
		UCraftingIngredientWidget* Widget = CreateWidget<UCraftingIngredientWidget>(this, IngredientWidgetClass);
		if (!Widget)
		{
			continue;
		}

		if (UHorizontalBoxSlot* BoxSlot = IngredientsBox->AddChildToHorizontalBox(Widget))
		{
			BoxSlot->SetPadding(FMargin(0.0f, 0.0f, 12.0f, 0.0f));
			BoxSlot->SetVerticalAlignment(VAlign_Center);
		}

		IngredientWidgets.Add(Widget);
	}
}

void UCraftingRecipeRowWidget::RefreshRow(const UInventoryComponent* Inventory)
{
	bCraftable = UCraftingLibrary::CanCraft(Inventory, Recipe);

	if (Recipe)
	{
		for (int32 Index = 0; Index < IngredientWidgets.Num() && Index < Recipe->Ingredients.Num(); ++Index)
		{
			const FCraftIngredient& Ingredient = Recipe->Ingredients[Index];
			if (UCraftingIngredientWidget* Widget = IngredientWidgets[Index])
			{
				Widget->SetIngredient(
					Ingredient.Item,
					UCraftingLibrary::GetOwnedQuantity(Inventory, Ingredient.Item),
					UCraftingLibrary::GetRequiredQuantity(Recipe, Ingredient.Item));
			}
		}
	}

	ApplyVisualState();
}

void UCraftingRecipeRowWidget::SetHighlighted(bool bInHighlighted)
{
	if (bHighlighted == bInHighlighted)
	{
		return;
	}

	bHighlighted = bInHighlighted;
	ApplyVisualState();
}

void UCraftingRecipeRowWidget::ApplyVisualState()
{
	if (RowBorder)
	{
		RowBorder->SetBrushColor(bHighlighted ? HighlightedBackground : (bCraftable ? AvailableBackground : UnavailableBackground));
	}

	const FLinearColor OutputColor = bCraftable ? AvailableOutputColor : UnavailableOutputColor;

	if (OutputIcon)
	{
		OutputIcon->SetColorAndOpacity(OutputColor);
	}

	if (OutputCountText)
	{
		OutputCountText->SetColorAndOpacity(FSlateColor(OutputColor));
	}

	if (OutputNameText)
	{
		OutputNameText->SetColorAndOpacity(FSlateColor(OutputColor));
	}

	BP_OnRowStateChanged(bCraftable, bHighlighted);
}

void UCraftingRecipeRowWidget::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);

	OnRowHovered.ExecuteIfBound(RowIndex);
}

FReply UCraftingRecipeRowWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		OnRowClicked.ExecuteIfBound(RowIndex);
		return FReply::Handled();
	}

	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}
