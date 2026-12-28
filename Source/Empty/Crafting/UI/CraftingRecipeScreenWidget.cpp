#include "Crafting/UI/CraftingRecipeScreenWidget.h"
#include "Crafting/UI/CraftingRecipeRowWidget.h"
#include "Crafting/UI/CraftingArrowWidget.h"
#include "Crafting/CraftingRecipe.h"
#include "Crafting/CraftingLibrary.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Inventory/Components/InventoryComponent.h"
#include "Inventory/Data/ItemDefinition.h"
#include "Inventory/World/WorldItemActor.h"
#include "Empty.h"

void UCraftingRecipeScreenWidget::OpenRecipe(UCraftingRecipe* InRecipe, UInventoryComponent* InInventory, TSubclassOf<AWorldItemActor> InDropActorClass)
{
	Recipe = InRecipe;
	Inventory = InInventory;
	DropActorClass = InDropActorClass;
	bReturnAfterFlash = false;
	bResetAfterFlash = false;
	FlashTimeLeft = 0.0f;
	SetFlashAmount(0.0f);

	if (RecipeRow)
	{
		RecipeRow->InitRow(Recipe, 0);
		RecipeRow->RefreshRow(Inventory.Get());
	}

	const UItemDefinition* Output = Recipe ? Recipe->OutputItem.Get() : nullptr;

	if (ResultIcon)
	{
		if (Output && Output->Icon)
		{
			ResultIcon->SetBrushFromTexture(Output->Icon, false);
			ResultIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			ResultIcon->SetVisibility(ESlateVisibility::Hidden);
		}
	}

	if (ResultNameText)
	{
		ResultNameText->SetText(Recipe ? Recipe->GetEffectiveDisplayName() : FText::GetEmpty());
	}

	BuildArrows();
	ResetProgress();
}

void UCraftingRecipeScreenWidget::CloseRecipe()
{
	Recipe = nullptr;
	Inventory.Reset();
	Arrows.Reset();
	Progress = 0;
	FlashTimeLeft = 0.0f;
	bReturnAfterFlash = false;
	bResetAfterFlash = false;
	SetFlashAmount(0.0f);

	if (ArrowsBox)
	{
		ArrowsBox->ClearChildren();
	}
}

void UCraftingRecipeScreenWidget::RefreshRecipe()
{
	if (RecipeRow && Recipe)
	{
		RecipeRow->RefreshRow(Inventory.Get());
	}
}

void UCraftingRecipeScreenWidget::BuildArrows()
{
	Arrows.Reset();

	if (!ArrowsBox)
	{
		return;
	}

	ArrowsBox->ClearChildren();

	if (!Recipe)
	{
		return;
	}

	if (!ArrowWidgetClass)
	{
		UE_LOG(LogEmpty, Warning, TEXT("%s: Arrow Widget Class is not set, the arrow combination cannot be shown."), *GetName());
		return;
	}

	for (int32 Index = 0; Index < Recipe->ArrowSequence.Num(); ++Index)
	{
		UCraftingArrowWidget* ArrowWidget = CreateWidget<UCraftingArrowWidget>(this, ArrowWidgetClass);
		if (!ArrowWidget)
		{
			continue;
		}

		if (UHorizontalBoxSlot* BoxSlot = ArrowsBox->AddChildToHorizontalBox(ArrowWidget))
		{
			BoxSlot->SetPadding(FMargin(Index == 0 ? 0.0f : ArrowSpacing, 0.0f, 0.0f, 0.0f));
			BoxSlot->SetVerticalAlignment(VAlign_Center);
		}

		ArrowWidget->SetArrow(Recipe->ArrowSequence[Index]);
		Arrows.Add(ArrowWidget);
	}
}

void UCraftingRecipeScreenWidget::ResetProgress()
{
	Progress = 0;
	for (UCraftingArrowWidget* ArrowWidget : Arrows)
	{
		if (ArrowWidget)
		{
			ArrowWidget->SetDone(false);
		}
	}
}

void UCraftingRecipeScreenWidget::HandleArrowInput(ECraftArrow Arrow)
{
	if (!Recipe || IsBusy() || !Recipe->ArrowSequence.IsValidIndex(Progress))
	{
		return;
	}

	if (Recipe->ArrowSequence[Progress] != Arrow)
	{
		if (Arrows.IsValidIndex(Progress) && Arrows[Progress])
		{
			Arrows[Progress]->PlayWrongFlash();
		}
		BP_OnWrongArrow(Arrow);
		return;
	}

	if (Arrows.IsValidIndex(Progress) && Arrows[Progress])
	{
		Arrows[Progress]->SetDone(true);
	}

	++Progress;
	BP_OnCorrectArrow(Arrow, Progress, Recipe->ArrowSequence.Num());

	if (Progress >= Recipe->ArrowSequence.Num())
	{
		CompleteCraft();
	}
}

void UCraftingRecipeScreenWidget::CompleteCraft()
{
	UInventoryComponent* InventoryPtr = Inventory.Get();
	const bool bCrafted = UCraftingLibrary::TryCraft(InventoryPtr, Recipe, DropActorClass);

	RefreshRecipe();

	const bool bCanCraftAgain = UCraftingLibrary::CanCraft(InventoryPtr, Recipe);

	if (!bCrafted)
	{
		ResetProgress();
		if (!bCanCraftAgain)
		{
			OnFinished.ExecuteIfBound();
		}
		return;
	}

	FlashTimeLeft = CraftFlashTime;
	bReturnAfterFlash = !bCanCraftAgain;
	bResetAfterFlash = bCanCraftAgain;
	BP_OnCrafted(Recipe);
}

void UCraftingRecipeScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (FlashTimeLeft <= 0.0f)
	{
		return;
	}

	FlashTimeLeft = FMath::Max(0.0f, FlashTimeLeft - InDeltaTime);
	const float Phase = 1.0f - FlashTimeLeft / CraftFlashTime;
	SetFlashAmount(FMath::Sin(Phase * PI));

	if (FlashTimeLeft <= 0.0f)
	{
		SetFlashAmount(0.0f);

		if (bResetAfterFlash)
		{
			bResetAfterFlash = false;
			ResetProgress();
		}

		if (bReturnAfterFlash)
		{
			bReturnAfterFlash = false;
			OnFinished.ExecuteIfBound();
		}
	}
}

void UCraftingRecipeScreenWidget::SetFlashAmount(float Amount)
{
	if (!ResultIcon)
	{
		return;
	}

	const float Scale = FMath::Lerp(1.0f, CraftFlashScale, Amount);
	ResultIcon->SetRenderScale(FVector2D(Scale, Scale));
	ResultIcon->SetColorAndOpacity(FMath::Lerp(FLinearColor::White, CraftFlashColor, Amount));
}
