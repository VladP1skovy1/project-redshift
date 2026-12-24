#include "Crafting/UI/CraftingIngredientWidget.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Inventory/Data/ItemDefinition.h"

void UCraftingIngredientWidget::SetIngredient(const UItemDefinition* Item, int32 OwnedQuantity, int32 RequiredQuantity)
{
	bHasEnough = OwnedQuantity >= RequiredQuantity;

	if (ItemIcon)
	{
		if (Item && Item->Icon)
		{
			ItemIcon->SetBrushFromTexture(Item->Icon, false);
			ItemIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			ItemIcon->SetVisibility(ESlateVisibility::Hidden);
		}
	}

	if (CountText)
	{
		CountText->SetText(FText::Format(NSLOCTEXT("Crafting", "IngredientCount", "{0}/{1}"), OwnedQuantity, RequiredQuantity));
	}

	if (NameText)
	{
		NameText->SetText(Item ? Item->GetEffectiveDisplayName() : FText::GetEmpty());
	}

	SetColorAndOpacity(bHasEnough ? EnoughColor : MissingColor);

	BP_OnIngredientUpdated(Item, OwnedQuantity, RequiredQuantity, bHasEnough);
}
