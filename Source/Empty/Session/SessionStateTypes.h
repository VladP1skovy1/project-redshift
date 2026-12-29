#pragma once

#include "CoreMinimal.h"
#include "Inventory/Data/InventoryTypes.h"
#include "SessionStateTypes.generated.h"

class AShooterWeapon;
class UCollectibleDefinition;
class UItemDefinition;

/**
 * Snapshot of a single weapon's ammo state preserved across level transitions.
 */
USTRUCT(BlueprintType)
struct EMPTY_API FWeaponAmmoSnapshot
{
	GENERATED_BODY()

	/** Inventory item definition that spawned this weapon (nullptr for non-inventory default weapons). */
	UPROPERTY()
	TObjectPtr<const UItemDefinition> InventoryDefinition = nullptr;

	/** Concrete weapon actor class (fallback key when InventoryDefinition is null). */
	UPROPERTY()
	TSubclassOf<AShooterWeapon> WeaponClass = nullptr;

	/** Bullets currently loaded in the magazine. */
	UPROPERTY()
	int32 CurrentBullets = 0;

	/** Reserve ammo count (-1 when infinite reserve ammo). */
	UPROPERTY()
	int32 ReserveAmmo = 0;
};

/**
 * Snapshot of AShooterCharacter-specific runtime state preserved across level transitions.
 */
USTRUCT(BlueprintType)
struct EMPTY_API FShooterCharacterSnapshot
{
	GENERATED_BODY()

	/** True once populated from a live AShooterCharacter. */
	UPROPERTY()
	bool bIsValid = false;

	/** Remaining hit points at the time of travel. */
	UPROPERTY()
	float CurrentHP = 0.0f;

	/** Saved magazine and reserve counts for each owned weapon. */
	UPROPERTY()
	TArray<FWeaponAmmoSnapshot> WeaponAmmoStates;

	/** Inventory item definition of the weapon held in hands (if any). */
	UPROPERTY()
	TObjectPtr<const UItemDefinition> EquippedWeaponDefinition = nullptr;

	/** Weapon class of the weapon held in hands (fallback when EquippedWeaponDefinition is null). */
	UPROPERTY()
	TSubclassOf<AShooterWeapon> EquippedWeaponClass = nullptr;

	/** True when the player had weapons but explicitly holstered them before traveling. */
	UPROPERTY()
	bool bWasHolstered = false;
};

/**
 * Complete in-memory player state snapshot persisted across level loads by UPlayerSessionStateSubsystem.
 * All UObject references are UPROPERTY-tracked so Unreal's level-travel GC preserves referenced data assets.
 */
USTRUCT(BlueprintType)
struct EMPTY_API FPlayerSessionSnapshot
{
	GENERATED_BODY()

	/** True when InventorySlots contains a valid saved inventory state. */
	UPROPERTY()
	bool bHasSavedInventory = false;

	/** Saved inventory capacity at the time of capture. */
	UPROPERTY()
	int32 InventoryCapacity = 0;

	/** Full slot-by-slot inventory snapshot (definitions, quantities, instanced fragments, lock flags). */
	UPROPERTY()
	TArray<FInventorySlot> InventorySlots;

	/** True when CollectedEntries contains a valid saved collectibles state. */
	UPROPERTY()
	bool bHasSavedCollectibles = false;

	/** Ordered, deduplicated list of discovered text collectibles. */
	UPROPERTY()
	TArray<TObjectPtr<const UCollectibleDefinition>> CollectedEntries;

	/** Shooter character HP, weapon ammo, and equipped weapon state (preserved when traveling to/from shooter levels). */
	UPROPERTY()
	FShooterCharacterSnapshot ShooterState;

	/** True when the player actor also carried a UHealthComponent whose health was captured. */
	UPROPERTY()
	bool bHasSavedHealthComponent = false;

	/** Captured UHealthComponent health value. */
	UPROPERTY()
	float HealthComponentValue = 0.0f;
};

/**
 * Optional arrival spawn override applied once when the player enters the destination level.
 * Supports either an exact world location/rotation (without moving any PlayerStart) or a tagged APlayerStart.
 */
USTRUCT(BlueprintType)
struct EMPTY_API FLevelTravelSpawnOverride
{
	GENERATED_BODY()

	/** When true, teleports the player to CustomLocation on arrival without moving any PlayerStart. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Travel|Spawn")
	bool bUseCustomLocation = false;

	/** Exact world coordinates in the destination level where the player arrives. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Travel|Spawn", meta = (EditCondition = "bUseCustomLocation", EditConditionHides))
	FVector CustomLocation = FVector::ZeroVector;

	/** When true, also aligns the player and camera to CustomRotation on arrival. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Travel|Spawn", meta = (EditCondition = "bUseCustomLocation", EditConditionHides))
	bool bOverrideRotation = false;

	/** World rotation applied to the player and camera when bUseCustomLocation and bOverrideRotation are true. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Travel|Spawn", meta = (EditCondition = "bUseCustomLocation && bOverrideRotation", EditConditionHides))
	FRotator CustomRotation = FRotator::ZeroRotator;

	/** Optional APlayerStart::PlayerStartTag to spawn at when bUseCustomLocation is false. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Travel|Spawn", meta = (EditCondition = "!bUseCustomLocation", EditConditionHides))
	FName PlayerStartTag = NAME_None;

	bool HasOverride() const
	{
		return bUseCustomLocation || !PlayerStartTag.IsNone();
	}
};
