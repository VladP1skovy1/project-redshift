#include "Crafting/UI/CraftingScreenWidget.h"
#include "Crafting/UI/CraftingRecipeRowWidget.h"
#include "Crafting/UI/CraftingRecipeScreenWidget.h"
#include "Crafting/CraftingStation.h"
#include "Crafting/CraftingRecipe.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Inventory/Components/InventoryComponent.h"
#include "Inventory/UI/InventoryGridWidget.h"
#include "Inventory/UI/ItemDragDropOperation.h"
#include "EmptyCharacter.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Empty.h"

static bool KeyToCraftArrow(const FKey& Key, ECraftArrow& OutArrow)
{
	if (Key == EKeys::Up || Key == EKeys::W)
	{
		OutArrow = ECraftArrow::Up;
		return true;
	}
	if (Key == EKeys::Down || Key == EKeys::S)
	{
		OutArrow = ECraftArrow::Down;
		return true;
	}
	if (Key == EKeys::Left || Key == EKeys::A)
	{
		OutArrow = ECraftArrow::Left;
		return true;
	}
	if (Key == EKeys::Right || Key == EKeys::D)
	{
		OutArrow = ECraftArrow::Right;
		return true;
	}
	return false;
}

UCraftingScreenWidget::UCraftingScreenWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UCraftingScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (PlayerInventoryGrid)
	{
		PlayerInventoryGrid->OnSlotHoverChanged.BindUObject(this, &UCraftingScreenWidget::HandleSlotHoverChanged);
	}

	if (RecipeScreen)
	{
		RecipeScreen->OnFinished.BindUObject(this, &UCraftingScreenWidget::HandleRecipeFinished);
	}

	SetRecipeVisible(bRecipeOpen);
}

void UCraftingScreenWidget::NativeDestruct()
{
	CloseScreen();

	Super::NativeDestruct();
}

void UCraftingScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (IsVisible() && !HasAnyUserFocus() && !HasFocusedDescendants() && !UWidgetBlueprintLibrary::IsDragDropping())
	{
		SetKeyboardFocus();
	}
}

void UCraftingScreenWidget::OpenForStation(ACraftingStation* InStation, UInventoryComponent* InInventory)
{
	CloseScreen();

	Station = InStation;
	Inventory = InInventory;

	if (TitleText && InStation)
	{
		TitleText->SetText(InStation->GetStationName());
	}

	if (PlayerInventoryGrid && InInventory)
	{
		PlayerInventoryGrid->BindToInventory(InInventory, nullptr);
	}

	if (InInventory)
	{
		InInventory->OnSlotUpdated.AddUniqueDynamic(this, &UCraftingScreenWidget::HandleInventorySlotUpdated);
		InInventory->OnInventoryReset.AddUniqueDynamic(this, &UCraftingScreenWidget::HandleInventoryReset);
	}

	SetRecipeVisible(false);
	BuildRows();
	RefreshRows();

	if (RecipeList)
	{
		RecipeList->ScrollToStart();
	}

	SetHighlightedIndex(Rows.Num() > 0 ? 0 : INDEX_NONE, false);
}

void UCraftingScreenWidget::CloseScreen()
{
	if (Inventory.IsValid())
	{
		Inventory->OnSlotUpdated.RemoveDynamic(this, &UCraftingScreenWidget::HandleInventorySlotUpdated);
		Inventory->OnInventoryReset.RemoveDynamic(this, &UCraftingScreenWidget::HandleInventoryReset);
	}

	if (PlayerInventoryGrid)
	{
		PlayerInventoryGrid->UnbindInventory();
	}

	if (RecipeScreen)
	{
		RecipeScreen->CloseRecipe();
	}
	SetRecipeVisible(false);

	ClearRows();

	Station.Reset();
	Inventory.Reset();
	HoveredInventory.Reset();
	HoveredSlotIndex = INDEX_NONE;
}

void UCraftingScreenWidget::BuildRows()
{
	ClearRows();

	if (!RecipeList || !Station.IsValid())
	{
		return;
	}

	if (!RecipeRowClass)
	{
		UE_LOG(LogEmpty, Warning, TEXT("%s: Recipe Row Class is not set, the recipe list will be empty."), *GetName());
		return;
	}

	const TArray<UCraftingRecipe*> Recipes = Station->GetRecipes();
	for (UCraftingRecipe* Recipe : Recipes)
	{
		UCraftingRecipeRowWidget* Row = CreateWidget<UCraftingRecipeRowWidget>(this, RecipeRowClass);
		if (!Row)
		{
			continue;
		}

		const int32 RowIndex = Rows.Num();
		RecipeList->AddChild(Row);
		Row->InitRow(Recipe, RowIndex);
		Row->OnRowHovered.BindUObject(this, &UCraftingScreenWidget::HandleRowHovered);
		Row->OnRowClicked.BindUObject(this, &UCraftingScreenWidget::HandleRowClicked);
		Rows.Add(Row);
	}
}

void UCraftingScreenWidget::ClearRows()
{
	for (UCraftingRecipeRowWidget* Row : Rows)
	{
		if (Row)
		{
			Row->OnRowHovered.Unbind();
			Row->OnRowClicked.Unbind();
		}
	}

	Rows.Reset();
	HighlightedIndex = INDEX_NONE;

	if (RecipeList)
	{
		RecipeList->ClearChildren();
	}
}

void UCraftingScreenWidget::RefreshRows()
{
	const UInventoryComponent* InventoryPtr = Inventory.Get();
	for (UCraftingRecipeRowWidget* Row : Rows)
	{
		if (Row)
		{
			Row->RefreshRow(InventoryPtr);
		}
	}
}

void UCraftingScreenWidget::SetHighlightedIndex(int32 NewIndex, bool bScrollIntoView)
{
	if (!Rows.IsValidIndex(NewIndex))
	{
		NewIndex = INDEX_NONE;
	}

	if (Rows.IsValidIndex(HighlightedIndex) && HighlightedIndex != NewIndex && Rows[HighlightedIndex])
	{
		Rows[HighlightedIndex]->SetHighlighted(false);
	}

	HighlightedIndex = NewIndex;

	if (Rows.IsValidIndex(HighlightedIndex) && Rows[HighlightedIndex])
	{
		Rows[HighlightedIndex]->SetHighlighted(true);

		if (bScrollIntoView && RecipeList)
		{
			RecipeList->ScrollWidgetIntoView(Rows[HighlightedIndex], true, EDescendantScrollDestination::IntoView);
		}
	}
}

void UCraftingScreenWidget::ChooseRow(int32 RowIndex)
{
	if (!Rows.IsValidIndex(RowIndex) || !Rows[RowIndex] || !Rows[RowIndex]->IsCraftable())
	{
		return;
	}

	UCraftingRecipe* Recipe = Rows[RowIndex]->GetRecipe();
	OnRecipeChosen.Broadcast(Recipe);
	BP_OnRecipeChosen(Recipe);
	OpenRecipe(Recipe);
}

void UCraftingScreenWidget::OpenRecipe(UCraftingRecipe* Recipe)
{
	if (!Recipe || !RecipeScreen)
	{
		return;
	}

	RecipeScreen->OpenRecipe(Recipe, Inventory.Get(), Station.IsValid() ? Station->GetDropActorClass() : nullptr);
	SetRecipeVisible(true);
	SetKeyboardFocus();
}

void UCraftingScreenWidget::ReturnToList()
{
	if (!bRecipeOpen)
	{
		return;
	}

	if (RecipeScreen)
	{
		RecipeScreen->CloseRecipe();
	}

	SetRecipeVisible(false);
	RefreshRows();
	SetHighlightedIndex(HighlightedIndex, true);
	SetKeyboardFocus();
}

void UCraftingScreenWidget::SetRecipeVisible(bool bVisible)
{
	bRecipeOpen = bVisible && RecipeScreen != nullptr;

	if (RecipeScreen)
	{
		RecipeScreen->SetVisibility(bRecipeOpen ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (RecipeList)
	{
		RecipeList->SetVisibility(bRecipeOpen ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
}

void UCraftingScreenWidget::HandleRecipeFinished()
{
	ReturnToList();
}

FReply UCraftingScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();

	if (bRecipeOpen)
	{
		if (Key == EKeys::Escape)
		{
			ReturnToList();
			return FReply::Handled();
		}

		if (Key == EKeys::Tab)
		{
			OnCloseRequested.Broadcast();
			return FReply::Handled();
		}

		ECraftArrow Arrow;
		if (RecipeScreen && KeyToCraftArrow(Key, Arrow))
		{
			if (!InKeyEvent.IsRepeat())
			{
				RecipeScreen->HandleArrowInput(Arrow);
			}
			return FReply::Handled();
		}

		if (Key == EKeys::Enter || Key == EKeys::SpaceBar)
		{
			return FReply::Handled();
		}
	}

	if (Key == EKeys::Escape || Key == EKeys::Tab)
	{
		OnCloseRequested.Broadcast();
		return FReply::Handled();
	}

	if (Key == EKeys::Up || Key == EKeys::Down || Key == EKeys::W || Key == EKeys::S)
	{
		if (Rows.Num() > 0)
		{
			const int32 Step = (Key == EKeys::Up || Key == EKeys::W) ? -1 : 1;
			const int32 Start = Rows.IsValidIndex(HighlightedIndex) ? HighlightedIndex : (Step > 0 ? -1 : Rows.Num());
			SetHighlightedIndex(FMath::Clamp(Start + Step, 0, Rows.Num() - 1), true);
		}
		return FReply::Handled();
	}

	if (Key == EKeys::Enter || Key == EKeys::SpaceBar)
	{
		ChooseRow(HighlightedIndex);
		return FReply::Handled();
	}

	if (Key == EKeys::Q && HoveredInventory.IsValid() && HoveredSlotIndex != INDEX_NONE)
	{
		if (!HoveredInventory->IsSlotEmpty(HoveredSlotIndex))
		{
			DropFromSlot(HoveredInventory.Get(), HoveredSlotIndex, InKeyEvent.IsShiftDown() ? 1 : -1);
		}
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

bool UCraftingScreenWidget::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	const UItemDragDropOperation* ItemOperation = Cast<UItemDragDropOperation>(InOperation);
	if (!ItemOperation || !ItemOperation->SourceInventory.IsValid())
	{
		return Super::NativeOnDrop(InGeometry, InDragDropEvent, InOperation);
	}

	DropFromSlot(ItemOperation->SourceInventory.Get(), ItemOperation->SourceSlotIndex, ItemOperation->DragQuantity);
	return true;
}

void UCraftingScreenWidget::DropFromSlot(UInventoryComponent* SourceInventory, int32 SlotIndex, int32 Quantity)
{
	if (AEmptyCharacter* Character = Cast<AEmptyCharacter>(GetOwningPlayerPawn()))
	{
		Character->DropItemFromInventory(SourceInventory, SlotIndex, Quantity);
	}
}

void UCraftingScreenWidget::HandleRowHovered(int32 RowIndex)
{
	SetHighlightedIndex(RowIndex, false);
}

void UCraftingScreenWidget::HandleRowClicked(int32 RowIndex)
{
	SetHighlightedIndex(RowIndex, false);
	ChooseRow(RowIndex);
	SetKeyboardFocus();
}

void UCraftingScreenWidget::HandleSlotHoverChanged(UInventoryComponent* InInventory, int32 SlotIndex, bool bIsHovered)
{
	if (bIsHovered)
	{
		HoveredInventory = InInventory;
		HoveredSlotIndex = SlotIndex;
	}
	else if (HoveredInventory.Get() == InInventory && HoveredSlotIndex == SlotIndex)
	{
		HoveredInventory.Reset();
		HoveredSlotIndex = INDEX_NONE;
	}
}

void UCraftingScreenWidget::HandleInventorySlotUpdated(int32 SlotIndex)
{
	RefreshRows();

	if (bRecipeOpen && RecipeScreen)
	{
		RecipeScreen->RefreshRecipe();
	}
}

void UCraftingScreenWidget::HandleInventoryReset()
{
	RefreshRows();

	if (bRecipeOpen && RecipeScreen)
	{
		RecipeScreen->RefreshRecipe();
	}
}
