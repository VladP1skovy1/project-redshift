#include "Collectibles/Components/CollectiblesComponent.h"
#include "Collectibles/Data/CollectibleDefinition.h"

UCollectiblesComponent::UCollectiblesComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UCollectiblesComponent::BeginPlay()
{
	Super::BeginPlay();

	for (const TObjectPtr<const UCollectibleDefinition>& InitialEntry : InitialCollectibles)
	{
		TryCollect(InitialEntry.Get());
	}
}

bool UCollectiblesComponent::TryCollect(const UCollectibleDefinition* Definition)
{
	if (!Definition || HasCollected(Definition))
	{
		return false;
	}

	CollectedEntries.Add(Definition);
	OnCollectibleAdded.Broadcast(Definition);
	return true;
}

bool UCollectiblesComponent::HasCollected(const UCollectibleDefinition* Definition) const
{
	if (!Definition)
	{
		return false;
	}

	if (CollectedEntries.Contains(Definition))
	{
		return true;
	}

	return HasCollectedById(Definition->GetEffectiveCollectibleId());
}

bool UCollectiblesComponent::HasCollectedById(FName CollectibleId) const
{
	if (CollectibleId.IsNone())
	{
		return false;
	}

	for (const TObjectPtr<const UCollectibleDefinition>& Entry : CollectedEntries)
	{
		if (Entry && Entry->GetEffectiveCollectibleId() == CollectibleId)
		{
			return true;
		}
	}

	return false;
}

const UCollectibleDefinition* UCollectiblesComponent::GetCollectibleAt(int32 Index) const
{
	return CollectedEntries.IsValidIndex(Index) ? CollectedEntries[Index].Get() : nullptr;
}

void UCollectiblesComponent::ClearAll()
{
	if (CollectedEntries.IsEmpty())
	{
		return;
	}

	CollectedEntries.Reset();
	OnCollectiblesReset.Broadcast();
}

void UCollectiblesComponent::RestoreCollectedSnapshot(const TArray<TObjectPtr<const UCollectibleDefinition>>& SavedEntries)
{
	CollectedEntries.Reset(SavedEntries.Num());

	for (const TObjectPtr<const UCollectibleDefinition>& Entry : SavedEntries)
	{
		if (Entry && !HasCollected(Entry.Get()))
		{
			CollectedEntries.Add(Entry);
		}
	}

	OnCollectiblesReset.Broadcast();
}
