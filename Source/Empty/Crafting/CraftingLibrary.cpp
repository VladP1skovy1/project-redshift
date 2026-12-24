#include "Crafting/CraftingLibrary.h"
#include "Crafting/CraftingRecipe.h"
#include "Inventory/Components/InventoryComponent.h"
#include "Inventory/Data/InventoryTypes.h"
#include "Inventory/World/WorldItemActor.h"
#include "GameFramework/Actor.h"

int32 UCraftingLibrary::GetOwnedQuantity(const UInventoryComponent* Inventory, const UItemDefinition* Item)
{
	if (!Inventory || !Item)
	{
		return 0;
	}

	return Inventory->GetTotalQuantityOfItem(Item);
}

int32 UCraftingLibrary::GetRequiredQuantity(const UCraftingRecipe* Recipe, const UItemDefinition* Item)
{
	if (!Recipe || !Item)
	{
		return 0;
	}

	int32 Total = 0;
	for (const FCraftIngredient& Ingredient : Recipe->Ingredients)
	{
		if (Ingredient.Item == Item)
		{
			Total += FMath::Max(0, Ingredient.Quantity);
		}
	}

	return Total;
}

bool UCraftingLibrary::HasEnoughOf(const UInventoryComponent* Inventory, const UCraftingRecipe* Recipe, const UItemDefinition* Item)
{
	return GetOwnedQuantity(Inventory, Item) >= GetRequiredQuantity(Recipe, Item);
}

bool UCraftingLibrary::CanCraft(const UInventoryComponent* Inventory, const UCraftingRecipe* Recipe)
{
	if (!Inventory || !Recipe || !Recipe->IsRecipeValid())
	{
		return false;
	}

	for (const FCraftIngredient& Ingredient : Recipe->Ingredients)
	{
		if (!HasEnoughOf(Inventory, Recipe, Ingredient.Item))
		{
			return false;
		}
	}

	return true;
}

bool UCraftingLibrary::TryCraft(UInventoryComponent* Inventory, const UCraftingRecipe* Recipe, TSubclassOf<AWorldItemActor> DropActorClass)
{
	if (!CanCraft(Inventory, Recipe))
	{
		return false;
	}

	for (const FCraftIngredient& Ingredient : Recipe->Ingredients)
	{
		RemoveItem(Inventory, Ingredient.Item, Ingredient.Quantity);
	}

	const FInventoryItem Output = FInventoryItem::MakeFromDefinition(Recipe->OutputItem, Recipe->OutputQuantity);
	const FInventoryAddResult Result = Inventory->TryAddItem(Output);

	if (Result.RemainderQuantity > 0)
	{
		DropAtOwner(Inventory, Recipe->OutputItem, Result.RemainderQuantity, DropActorClass);
	}

	return true;
}

int32 UCraftingLibrary::RemoveItem(UInventoryComponent* Inventory, const UItemDefinition* Item, int32 Quantity)
{
	if (!Inventory || !Item || Quantity <= 0)
	{
		return 0;
	}

	int32 Remaining = Quantity;
	const TArray<FInventorySlot>& Slots = Inventory->GetAllSlots();

	for (int32 SlotIndex = Slots.Num() - 1; SlotIndex >= 0 && Remaining > 0; --SlotIndex)
	{
		const FInventorySlot& Slot = Slots[SlotIndex];
		if (Slot.IsEmpty() || Slot.Item.Definition != Item)
		{
			continue;
		}

		const int32 ToRemove = FMath::Min(Remaining, Slot.Item.Quantity);
		const FInventoryItem Removed = Inventory->RemoveFromSlot(SlotIndex, ToRemove);
		Remaining -= Removed.Quantity;
	}

	return Quantity - Remaining;
}

void UCraftingLibrary::DropAtOwner(UInventoryComponent* Inventory, const UItemDefinition* Item, int32 Quantity, TSubclassOf<AWorldItemActor> DropActorClass)
{
	const AActor* Owner = Inventory->GetOwner();
	if (!Owner)
	{
		return;
	}

	const FVector Forward = Owner->GetActorForwardVector().GetSafeNormal2D();
	const FVector Location = Owner->GetActorLocation() + Forward * 80.0f + FVector(0.0f, 0.0f, 20.0f);
	const FRotator Rotation(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f);

	AWorldItemActor::SpawnWorldItem(Inventory, DropActorClass, FInventoryItem::MakeFromDefinition(Item, Quantity), FTransform(Rotation, Location), Forward * 150.0f);
}
