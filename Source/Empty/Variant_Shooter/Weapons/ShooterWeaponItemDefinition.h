// Inventory item that represents a shooter weapon (pistol, rifle, stick, axe...)

#pragma once

#include "CoreMinimal.h"
#include "Inventory/Data/ItemDefinition.h"
#include "ShooterWeaponItemDefinition.generated.h"

class AShooterWeapon;

/**
 *  An inventory item that is a weapon.
 *  While it sits in the player's inventory the character owns that weapon (keys 1/2, mouse wheel, double-click in the inventory).
 *  Drop it / move it to a chest and the weapon is taken away.
 *  Create one Data Asset of this class per weapon (DA_Weapon_Pistol, DA_Weapon_Stick...).
 */
UCLASS(BlueprintType, Const)
class EMPTY_API UShooterWeaponItemDefinition : public UItemDefinition
{
	GENERATED_BODY()

public:

	UShooterWeaponItemDefinition()
	{
		Category = EItemCategory::Equipment;
		MaxStackSize = 1;
	}

	/** Weapon actor class given to the player while this item is in the inventory */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item|Weapon")
	TSubclassOf<AShooterWeapon> WeaponClass;
};
