// Loot table data asset: describes what an actor can drop

#include "Loot/LootTable.h"
#include "Inventory/Data/ItemDefinition.h"

int32 ULootTable::RollQuantity(const FLootEntry& Entry)
{
	const int32 Min = FMath::Max(1, Entry.MinQuantity);
	return FMath::RandRange(Min, FMath::Max(Min, Entry.MaxQuantity));
}

void ULootTable::AddToList(const UItemDefinition* Item, int32 Quantity, TArray<FInventoryItem>& OutItems)
{
	if (!Item || Quantity <= 0)
	{
		return;
	}

	for (FInventoryItem& Existing : OutItems)
	{
		if (Existing.Definition == Item)
		{
			Existing.Quantity += Quantity;
			return;
		}
	}

	OutItems.Add(FInventoryItem::MakeFromDefinition(Item, Quantity));
}

void ULootTable::RollEntries(const TArray<FLootEntry>& InEntries, TArray<FInventoryItem>& OutItems)
{
	for (const FLootEntry& Entry : InEntries)
	{
		if (Entry.Item && FMath::FRand() < Entry.DropChance)
		{
			AddToList(Entry.Item, RollQuantity(Entry), OutItems);
		}
	}
}

void ULootTable::RollLoot(TArray<FInventoryItem>& OutItems) const
{
	RollEntries(Drops, OutItems);

	if (RandomDropCount <= 0 || RandomDrops.IsEmpty() || FMath::FRand() >= RandomDropChance)
	{
		return;
	}

	float TotalWeight = 0.0f;
	for (const FLootEntry& Entry : RandomDrops)
	{
		if (Entry.Item)
		{
			TotalWeight += FMath::Max(0.0f, Entry.Weight);
		}
	}

	if (TotalWeight <= 0.0f)
	{
		return;
	}

	for (int32 Roll = 0; Roll < RandomDropCount; ++Roll)
	{
		float Pick = FMath::FRand() * TotalWeight;

		for (const FLootEntry& Entry : RandomDrops)
		{
			if (!Entry.Item)
			{
				continue;
			}

			Pick -= FMath::Max(0.0f, Entry.Weight);
			if (Pick <= 0.0f)
			{
				AddToList(Entry.Item, RollQuantity(Entry), OutItems);
				break;
			}
		}
	}
}
