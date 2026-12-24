#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CraftingLibrary.generated.h"

class UCraftingRecipe;
class UInventoryComponent;
class UItemDefinition;
class AWorldItemActor;

UCLASS()
class EMPTY_API UCraftingLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintPure, Category = "Crafting")
	static int32 GetOwnedQuantity(const UInventoryComponent* Inventory, const UItemDefinition* Item);

	UFUNCTION(BlueprintPure, Category = "Crafting")
	static int32 GetRequiredQuantity(const UCraftingRecipe* Recipe, const UItemDefinition* Item);

	UFUNCTION(BlueprintPure, Category = "Crafting")
	static bool HasEnoughOf(const UInventoryComponent* Inventory, const UCraftingRecipe* Recipe, const UItemDefinition* Item);

	UFUNCTION(BlueprintPure, Category = "Crafting")
	static bool CanCraft(const UInventoryComponent* Inventory, const UCraftingRecipe* Recipe);

	UFUNCTION(BlueprintCallable, Category = "Crafting")
	static int32 RemoveItem(UInventoryComponent* Inventory, const UItemDefinition* Item, int32 Quantity);

	UFUNCTION(BlueprintCallable, Category = "Crafting")
	static bool TryCraft(UInventoryComponent* Inventory, const UCraftingRecipe* Recipe, TSubclassOf<AWorldItemActor> DropActorClass);

private:

	static void DropAtOwner(UInventoryComponent* Inventory, const UItemDefinition* Item, int32 Quantity, TSubclassOf<AWorldItemActor> DropActorClass);
};
