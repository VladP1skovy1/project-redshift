// Drops loot when the owner dies (or when DropLoot is called)

#include "Loot/LootDropComponent.h"
#include "Combat/HealthComponent.h"
#include "Inventory/Components/InventoryComponent.h"
#include "Inventory/World/WorldItemActor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

ULootDropComponent::ULootDropComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void ULootDropComponent::BeginPlay()
{
	Super::BeginPlay();

	if (bDropOnDeath)
	{
		if (UHealthComponent* Health = GetOwner() ? GetOwner()->FindComponentByClass<UHealthComponent>() : nullptr)
		{
			BoundHealth = Health;
			DeathHandle = Health->OnDeathNative.AddUObject(this, &ULootDropComponent::HandleOwnerDeath);
		}
	}
}

void ULootDropComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (BoundHealth.IsValid())
	{
		BoundHealth->OnDeathNative.Remove(DeathHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void ULootDropComponent::HandleOwnerDeath(UHealthComponent* HealthComponent, AController* Killer, AActor* DamageCauser)
{
	if (bOnlyWhenKilledByPlayer && !(Killer && Killer->IsPlayerController()))
	{
		return;
	}

	DropLoot(Killer);
}

TArray<FInventoryItem> ULootDropComponent::RollLoot() const
{
	TArray<FInventoryItem> Items;

	if (LootTable)
	{
		LootTable->RollLoot(Items);
	}

	ULootTable::RollEntries(ExtraLoot, Items);
	return Items;
}

void ULootDropComponent::DropLoot(AController* Killer, bool bAllowRepeat)
{
	if (bHasDropped && !bAllowRepeat)
	{
		return;
	}

	bHasDropped = true;

	TArray<FInventoryItem> Items = RollLoot();
	if (Items.IsEmpty())
	{
		return;
	}

	// optionally put everything straight into the killer's inventory
	if (DropMode == ELootDropMode::GiveToKiller && Killer)
	{
		APawn* KillerPawn = Killer->GetPawn();
		if (UInventoryComponent* Inventory = KillerPawn ? KillerPawn->FindComponentByClass<UInventoryComponent>() : nullptr)
		{
			for (FInventoryItem& Item : Items)
			{
				const FInventoryAddResult Result = Inventory->TryAddItem(Item);
				Item.Quantity = Result.RemainderQuantity;
			}

			Items.RemoveAll([](const FInventoryItem& Item) { return Item.Quantity <= 0; });
		}
	}

	// everything left over (or all of it in DropToWorld mode) falls on the ground
	SpawnItemsInWorld(Items, GetOwner()->GetActorLocation());

	OnLootDropped.Broadcast(Items, Killer);
}

void ULootDropComponent::SpawnItemsInWorld(const TArray<FInventoryItem>& Items, FVector Location) const
{
	for (const FInventoryItem& Item : Items)
	{
		if (!Item.IsValid() || Item.Quantity <= 0)
		{
			continue;
		}

		// scatter around the owner and pop up a little
		const FVector2D Offset = FMath::RandPointInCircle(ScatterRadius);
		const FVector SpawnLocation = Location + FVector(Offset.X, Offset.Y, DropHeight);

		const FVector HorizontalDir = FVector(Offset.X, Offset.Y, 0.0f).GetSafeNormal();
		const FVector RandomDir = HorizontalDir.IsNearlyZero() ? FMath::VRand().GetSafeNormal2D() : HorizontalDir;
		const FVector Launch = RandomDir * LaunchHorizontalSpeed + FVector::UpVector * LaunchUpSpeed;

		const FRotator RandomYaw(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f);

		AWorldItemActor::SpawnWorldItem(GetOwner(), WorldItemClass, Item, FTransform(RandomYaw, SpawnLocation), Launch);
	}
}
