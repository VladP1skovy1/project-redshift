// Drops loot when the owner dies (or when DropLoot is called)

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Loot/LootTable.h"
#include "LootDropComponent.generated.h"

class AWorldItemActor;
class UHealthComponent;
class AController;

UENUM(BlueprintType)
enum class ELootDropMode : uint8
{
	/** Items fall on the ground around the owner and can be picked up with E */
	DropToWorld,

	/** Items go straight into the killer's inventory; what does not fit drops on the ground */
	GiveToKiller
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLootDropped, const TArray<FInventoryItem>&, Items, AController*, Receiver);

/**
 *  Rolls a loot table and drops the result.
 *  If the owner has a UHealthComponent, loot is dropped automatically on death.
 */
UCLASS(ClassGroup=(Loot), meta=(BlueprintSpawnableComponent))
class EMPTY_API ULootDropComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	ULootDropComponent();

	/** Shared loot table asset (can be reused by many mob types) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot")
	TObjectPtr<const ULootTable> LootTable;

	/** Extra drops for this actor only, rolled in addition to the table */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot")
	TArray<FLootEntry> ExtraLoot;

	/** Where the loot goes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot")
	ELootDropMode DropMode = ELootDropMode::DropToWorld;

	/** Drop automatically when the owner's Health component reports death */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot")
	bool bDropOnDeath = true;

	/** Only drop if the killer was a player (not killed by other mobs, falling, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot")
	bool bOnlyWhenKilledByPlayer = false;

	/** Pickup actor class to spawn. Leave empty for the default AWorldItemActor (or set BP_WorldItem) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot|World Drop")
	TSubclassOf<AWorldItemActor> WorldItemClass;

	/** Height above the owner's origin where pickups spawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot|World Drop", meta=(Units="cm"))
	float DropHeight = 40.0f;

	/** Pickups are scattered randomly within this radius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot|World Drop", meta=(ClampMin=0, Units="cm"))
	float ScatterRadius = 40.0f;

	/** Small pop when dropped: horizontal speed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot|World Drop", meta=(ClampMin=0))
	float LaunchHorizontalSpeed = 150.0f;

	/** Small pop when dropped: upward speed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Loot|World Drop", meta=(ClampMin=0))
	float LaunchUpSpeed = 250.0f;

	/** Called after loot was dropped / given. Receiver is the killer controller (may be null) */
	UPROPERTY(BlueprintAssignable, Category="Loot")
	FOnLootDropped OnLootDropped;

	/** Rolls the loot without dropping it */
	UFUNCTION(BlueprintCallable, Category="Loot")
	TArray<FInventoryItem> RollLoot() const;

	/** Rolls and drops the loot. Does nothing the second time unless bAllowRepeat */
	UFUNCTION(BlueprintCallable, Category="Loot")
	void DropLoot(AController* Killer = nullptr, bool bAllowRepeat = false);

	/** Spawns the given items as pickups around Location */
	UFUNCTION(BlueprintCallable, Category="Loot")
	void SpawnItemsInWorld(const TArray<FInventoryItem>& Items, FVector Location) const;

protected:

	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void HandleOwnerDeath(UHealthComponent* HealthComponent, AController* Killer, AActor* DamageCauser);

	TWeakObjectPtr<UHealthComponent> BoundHealth;
	FDelegateHandle DeathHandle;

	bool bHasDropped = false;
};
