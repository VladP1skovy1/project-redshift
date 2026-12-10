// Loot table data asset: describes what an actor can drop

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Inventory/Data/InventoryTypes.h"
#include "LootTable.generated.h"

class UItemDefinition;

/** One possible drop */
USTRUCT(BlueprintType)
struct EMPTY_API FLootEntry
{
	GENERATED_BODY()

	/** Item to drop */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot")
	TObjectPtr<const UItemDefinition> Item;

	/** Minimum quantity when this entry drops */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot", meta=(ClampMin=1))
	int32 MinQuantity = 1;

	/** Maximum quantity when this entry drops */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot", meta=(ClampMin=1))
	int32 MaxQuantity = 1;

	/** Chance (0..1) that this item drops (1 = always). Used in the Drops list */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot", meta=(ClampMin=0, ClampMax=1))
	float DropChance = 1.0f;

	/** How likely this item is picked compared to the others. Used in the Random Drops list (2 = twice as likely as 1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot", meta=(ClampMin=0))
	float Weight = 1.0f;
};

/**
 *  What an actor drops.
 *  - Drops: every item is rolled on its own with its DropChance (1 = always drops).
 *  - Random Drops: only RandomDropCount items are picked from this list, chosen by Weight
 *    (e.g. "one random trophy: fang 70%, claw 25%, rare pelt 5%").
 *  Same items are merged into one stack.
 */
UCLASS(BlueprintType, Const)
class EMPTY_API ULootTable : public UDataAsset
{
	GENERATED_BODY()

public:

	/** Each item rolled on its own (meat 2-4 at 100%, hide 1 at 50%...) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot")
	TArray<FLootEntry> Drops;

	/** "Pick N from this list": only RandomDropCount items are chosen, by Weight */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot|Random Drops")
	TArray<FLootEntry> RandomDrops;

	/** How many items to pick from Random Drops (0 = list is ignored) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot|Random Drops", meta=(ClampMin=0))
	int32 RandomDropCount = 1;

	/** Chance (0..1) that anything from Random Drops drops at all */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Loot|Random Drops", meta=(ClampMin=0, ClampMax=1))
	float RandomDropChance = 1.0f;

	/** Rolls this table and appends the result to OutItems (merging same items) */
	UFUNCTION(BlueprintCallable, Category="Loot")
	void RollLoot(TArray<FInventoryItem>& OutItems) const;

	/** Rolls a loose list of entries (each with its own chance) and appends to OutItems */
	static void RollEntries(const TArray<FLootEntry>& InEntries, TArray<FInventoryItem>& OutItems);

	/** Adds Quantity of Item to the list, merging with an existing stack of the same item */
	static void AddToList(const UItemDefinition* Item, int32 Quantity, TArray<FInventoryItem>& OutItems);

private:

	static int32 RollQuantity(const FLootEntry& Entry);
};
