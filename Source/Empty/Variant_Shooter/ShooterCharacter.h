// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EmptyCharacter.h"
#include "ShooterWeaponHolder.h"
#include "ShooterCharacter.generated.h"

class AShooterWeapon;
class UInputAction;
class UInputComponent;
class UPawnNoiseEmitterComponent;
class UAnimInstance;
class UItemDefinition;
class UInventoryComponent;
struct FShooterCharacterSnapshot;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBulletCountUpdatedDelegate, int32, MagazineSize, int32, Bullets);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDamagedDelegate, float, LifePercent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAimDownSightsChangedDelegate, bool, bAiming);

/**
 *  A player controllable first person shooter character
 *  Manages a weapon inventory through the IShooterWeaponHolder interface
 *  Manages health and death
 */
UCLASS(abstract)
class EMPTY_API AShooterCharacter : public AEmptyCharacter, public IShooterWeaponHolder
{
	GENERATED_BODY()
	
	/** AI Noise emitter component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UPawnNoiseEmitterComponent* PawnNoiseEmitter;

protected:

	/** Fire weapon input action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* FireAction;

	/** Switch weapon input action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* SwitchWeaponAction;

	/** Aim down sights input action (hold) */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* AimDownSightsAction;

	/** Reload input action */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* ReloadAction;

	/** Next / previous weapon (Axis1D, bound to the mouse wheel) */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* CycleWeaponAction;

	/** Select weapon by slot: element 0 = key 1, element 1 = key 2, ... */
	UPROPERTY(EditAnywhere, Category ="Input")
	TArray<UInputAction*> WeaponSlotActions;

	/** Crouch input action (e.g. Left Ctrl) */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* CrouchAction;

	/** If true, pressing crouch toggles it. If false, you crouch while the key is held */
	UPROPERTY(EditAnywhere, Category ="Movement|Crouch")
	bool bToggleCrouch = false;

	/** How fast the camera goes down / up when crouching */
	UPROPERTY(EditAnywhere, Category ="Movement|Crouch", meta = (ClampMin = 1, ClampMax = 50))
	float CrouchCameraInterpSpeed = 12.0f;

	/** How far the camera drops when crouched. 0 = use the capsule height difference */
	UPROPERTY(EditAnywhere, Category ="Movement|Crouch", meta = (ClampMin = 0, ClampMax = 150, Units = "cm"))
	float CrouchCameraDrop = 48.0f;

	/** Hide the legs of the first person body while crouched (there's no crouch animation yet, so they'd go through the floor) */
	UPROPERTY(EditAnywhere, Category ="Movement|Crouch")
	bool bHideFirstPersonLegsWhenCrouched = true;

	/** Leg root bones hidden by bHideFirstPersonLegsWhenCrouched (children are hidden too) */
	UPROPERTY(EditAnywhere, Category ="Movement|Crouch")
	TArray<FName> FirstPersonLegBones = { FName("thigh_l"), FName("thigh_r") };

	/** True while the first person legs are hidden */
	bool bFirstPersonLegsHidden = false;

	/** 0 = standing camera, 1 = crouched camera */
	float CrouchAlpha = 0.0f;

	/** Put the weapon away / take it back out (e.g. X) */
	UPROPERTY(EditAnywhere, Category ="Input")
	UInputAction* HolsterAction;

	/** Pressing the number key of the weapon in your hands twice within this time puts it away */
	UPROPERTY(EditAnywhere, Category ="Weapons", meta = (ClampMin = 0.05, ClampMax = 1, Units = "s"))
	float DoubleTapTime = 0.3f;

	/** Arms AnimBP used with no weapon in hands. Empty = the one the character starts with */
	UPROPERTY(EditAnywhere, Category ="Weapons")
	TSubclassOf<UAnimInstance> UnarmedFirstPersonAnimClass;

	/** Body AnimBP used with no weapon in hands. Empty = the one the character starts with */
	UPROPERTY(EditAnywhere, Category ="Weapons")
	TSubclassOf<UAnimInstance> UnarmedThirdPersonAnimClass;

	/** Weapon to take back out after putting it away */
	TWeakObjectPtr<AShooterWeapon> LastEquippedWeapon;

	/** Double tap tracking for the number keys */
	int32 LastSlotPressed = 0;
	float LastSlotPressTime = -1000.0f;
	bool bLastSlotPressWasHolding = false;

	/** Weapons the character spawns with (e.g. a knife) */
	UPROPERTY(EditAnywhere, Category ="Weapons")
	TArray<TSubclassOf<AShooterWeapon>> DefaultWeapons;

	/** How fast the camera zooms in and out when aiming */
	UPROPERTY(EditAnywhere, Category ="Aim|Down Sights", meta = (ClampMin = 1, ClampMax = 50))
	float AimDownSightsInterpSpeed = 15.0f;

	/** Walk speed multiplier while aiming down sights */
	UPROPERTY(EditAnywhere, Category ="Aim|Down Sights", meta = (ClampMin = 0.1, ClampMax = 1))
	float AimDownSightsWalkSpeedMultiplier = 0.6f;

	/** True while the aim button is held */
	bool bWantsToAimDownSights = false;

	/** True while actually aiming (button held, weapon supports it, not reloading) */
	UPROPERTY(BlueprintReadOnly, Category ="Aim|Down Sights")
	bool bIsAimingDownSights = false;

	/** How fast the weapon dips down / comes back up while reloading */
	UPROPERTY(EditAnywhere, Category ="Ammo|Reload", meta = (ClampMin = 1, ClampMax = 50))
	float ReloadDipInterpSpeed = 8.0f;

	/** 0..1 blend of the aim down sights weapon offset */
	float AimDownSightsAlpha = 0.0f;

	/** 0..1 blend of the procedural reload motion */
	float ReloadAlpha = 0.0f;

	/** Default placement of the arms mesh and camera, cached on BeginPlay */
	FVector DefaultArmsRelativeLocation = FVector::ZeroVector;
	FRotator DefaultArmsRelativeRotation = FRotator::ZeroRotator;

	// --- recoil state ---

	/** Camera kick still waiting to be applied (Pitch up, Yaw right) */
	FRotator PendingRecoil = FRotator::ZeroRotator;

	/** Part of the applied kick the camera will give back on its own */
	FRotator RecoverableRecoil = FRotator::ZeroRotator;

	/** Time of the last recoil kick */
	float LastRecoilTime = -1000.0f;

	/** Control pitch at the end of the last recoil update, used to detect the player pulling down */
	float LastRecoilControlPitch = 0.0f;
	bool bRecoilPitchTracked = false;

	/** Current visual weapon kick (view space offset) and its 0..1 strength */
	FVector WeaponKickOffset = FVector::ZeroVector;
	float WeaponKickAlpha = 0.0f;

	/** Moves the first person arms to lighting channel 1 and makes the level's lights also light channel 1,
	 *  so muzzle flashes (channel 0 only) light the world but not the hands */
	void SetupFirstPersonLightingChannels();

	/** Applies pending camera recoil and recovery */
	void UpdateRecoil(float DeltaSeconds);

	/** Handle for the arms "bone transforms finalized" callback */
	FDelegateHandle ArmsBonesFinalizedHandle;
	FVector DefaultCameraRelativeLocation = FVector::ZeroVector;

	/** Camera FOV and walk speed when not aiming, cached on BeginPlay */
	float DefaultFieldOfView = 90.0f;
	float DefaultMaxWalkSpeed = 600.0f;

	/** Name of the first person mesh weapon socket */
	UPROPERTY(EditAnywhere, Category ="Weapons")
	FName FirstPersonWeaponSocket = FName("HandGrip_R");

	/** Name of the third person mesh weapon socket */
	UPROPERTY(EditAnywhere, Category ="Weapons")
	FName ThirdPersonWeaponSocket = FName("HandGrip_R");

	/** Max distance to use for aim traces */
	UPROPERTY(EditAnywhere, Category ="Aim", meta = (ClampMin = 0, ClampMax = 100000, Units = "cm"))
	float MaxAimDistance = 10000.0f;

	/** Max HP this character can have */
	UPROPERTY(EditAnywhere, Category="Health")
	float MaxHP = 500.0f;

	/** Current HP remaining to this character */
	float CurrentHP = 0.0f;

	/** Team ID for this character*/
	UPROPERTY(EditAnywhere, Category="Team")
	uint8 TeamByte = 0;

	/** Actor tag to grant this character when it dies */
	UPROPERTY(EditAnywhere, Category="Team")
	FName DeathTag = FName("Dead");

	/** Tag to pass to weapons and projectiles to identify their AI perception noise as player-generated */
	UPROPERTY(EditAnywhere, Category="Tags")
	FName PlayerTag = FName("Player");

	/** List of weapons picked up by the character */
	TArray<AShooterWeapon*> OwnedWeapons;

	/** Weapon currently equipped and ready to shoot with */
	TObjectPtr<AShooterWeapon> CurrentWeapon;

	UPROPERTY(EditAnywhere, Category ="Destruction", meta = (ClampMin = 0, ClampMax = 10, Units = "s"))
	float RespawnTime = 5.0f;

	FTimerHandle RespawnTimer;

public:

	/** Bullet count updated delegate */
	FBulletCountUpdatedDelegate OnBulletCountUpdated;

	/** Damaged delegate */
	FDamagedDelegate OnDamaged;

	/** Aim down sights started / stopped (used by the HUD to hide the crosshair) */
	FAimDownSightsChangedDelegate OnAimDownSightsChanged;

public:

	/** Constructor */
	AShooterCharacter();

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

	/** Updates aim down sights state and camera zoom */
	virtual void Tick(float DeltaSeconds) override;

	/** Moves the arms so the sight lines up with the screen center (ADS) and dips the weapon while reloading.
	 *  The camera is kept in place, so only the arms and weapon move on screen */
	void UpdateFirstPersonWeaponOffset();

	/** Called every frame right after the arms animation has finished, so the offsets use this frame's pose (no jitter) */
	UFUNCTION()
	void OnArmsBoneTransformsFinalized();

	/** Set up input action bindings */
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

	/** Wait until AShooterCharacter::BeginPlay finishes before restoring session state */
	virtual bool IsReadyForSessionRestore() const override { return bShooterBeginPlayCompleted; }

private:

	bool bShooterBeginPlayCompleted = false;

public:

	/** Handle incoming damage */
	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

public:

	/** Handles aim inputs from either controls or UI interfaces */
	virtual void DoAim(float Yaw, float Pitch) override;

	/** Handles move inputs from either controls or UI interfaces */
	virtual void DoMove(float Right, float Forward)  override;

	/** Handles jump start inputs from either controls or UI interfaces */
	virtual void DoJumpStart()  override;

	/** Handles jump end inputs from either controls or UI interfaces */
	virtual void DoJumpEnd()  override;

	/** Handles start firing input */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoStartFiring();

	/** Handles stop firing input */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoStopFiring();

	/** Handles switch weapon input */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoSwitchWeapon();

	/** Handles aim down sights press */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoStartAimDownSights();

	/** Handles aim down sights release */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoStopAimDownSights();

	/** Handles reload input */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoReload();

	/** Crouch key pressed */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoCrouchStart();

	/** Crouch key released */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoCrouchEnd();

	/** Equips the next (Direction > 0) or previous (Direction < 0) weapon */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoCycleWeapon(float Direction);

	/** Equips a weapon in the given number slot. Pressing again cycles weapons sharing the slot */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoSelectWeaponSlot(int32 Slot);

	/** Mouse wheel input */
	void CycleWeaponInput(const FInputActionValue& Value);

	/** Switches to the given owned weapon */
	void EquipWeapon(AShooterWeapon* Weapon);

	/** Puts the weapon away (hands only) or takes it back out */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoToggleHolster();

	/** Puts the current weapon away, leaving empty hands */
	void HolsterWeapon();

	// ---------------- Inventory integration ----------------

	/** Makes the owned weapons match the weapon items in the inventory (spawns new ones, removes dropped ones) */
	void SyncWeaponsWithInventory();

	/** Inventory changed */
	UFUNCTION()
	void OnInventorySlotUpdated(int32 SlotIndex);

	UFUNCTION()
	void OnInventoryReset();

	/** Spawns a weapon of the given class and adds it to the owned list. Optionally takes it into the hands */
	AShooterWeapon* SpawnOwnedWeapon(TSubclassOf<AShooterWeapon> WeaponClass, const UItemDefinition* FromItem, bool bEquip);

	/** Returns the owned weapon created from the given inventory item, if any */
	AShooterWeapon* FindWeaponForItem(const UItemDefinition* Item) const;

	/** True while the inventory / storage screen is open (clicks go to the UI, not to the weapon) */
	bool IsInventoryScreenOpen() const;

public:

	/** Takes the weapon in Inventory[SlotIndex] into the hands (or puts it away if it's already there).
	 *  Not bound to anything yet: can be called from an inventory widget / Blueprint later */
	UFUNCTION(BlueprintCallable, Category="Weapons")
	bool UseInventorySlot(UInventoryComponent* Inventory, int32 SlotIndex);

protected:

	/** Returns true if there are weapons but none is in the hands */
	UFUNCTION(BlueprintPure, Category="Weapons")
	bool IsHolstered() const { return !CurrentWeapon && OwnedWeapons.Num() > 0; }

public:

	//~Begin IShooterWeaponHolder interface

	/** Attaches a weapon's meshes to the owner */
	virtual void AttachWeaponMeshes(AShooterWeapon* Weapon) override;

	/** Plays the firing montage for the weapon */
	virtual void PlayFiringMontage(UAnimMontage* Montage) override;

	/** Applies weapon recoil to the owner */
	virtual void AddWeaponRecoil(float Recoil) override;

	/** Applies a full pattern recoil kick */
	virtual void ApplyWeaponRecoil(const FRotator& Kick, AShooterWeapon* Weapon) override;

	/** Plays a montage on the first and third person meshes */
	virtual void PlayWeaponMontage(UAnimMontage* Montage, bool bFirstPerson, bool bThirdPerson) override;

	/** Updates the weapon's HUD with the current ammo count */
	virtual void UpdateWeaponHUD(int32 CurrentAmmo, int32 MagazineSize) override;

	/** Calculates and returns the aim location for the weapon */
	virtual FVector GetWeaponTargetLocation() override;

	/** Gives a weapon of this class to the owner */
	virtual void AddWeaponClass(const TSubclassOf<AShooterWeapon>& WeaponClass) override;

	/** Activates the passed weapon */
	virtual void OnWeaponActivated(AShooterWeapon* Weapon) override;

	/** Deactivates the passed weapon */
	virtual void OnWeaponDeactivated(AShooterWeapon* Weapon) override;

	/** Notifies the owner that the weapon cooldown has expired and it's ready to shoot again */
	virtual void OnSemiWeaponRefire() override;

	/** Plays the reload montage, if any */
	virtual void OnWeaponReloadStarted(AShooterWeapon* Weapon, UAnimMontage* Montage, float Duration) override;

	/** Stops the reload montage */
	virtual void OnWeaponReloadCancelled(AShooterWeapon* Weapon, UAnimMontage* Montage) override;

	/** Returns true while aiming down sights (Blueprints / AnimBP can read bIsAimingDownSights) */
	virtual bool IsAimingDownSights() const override { return bIsAimingDownSights; }

	//~End IShooterWeaponHolder interface

protected:

	/** Returns true if the character already owns a weapon of the given class */
	AShooterWeapon* FindWeaponOfType(TSubclassOf<AShooterWeapon> WeaponClass) const;

	/** Called when this character's HP is depleted */
	void Die();

	/** Called to allow Blueprint code to react to this character's death */
	UFUNCTION(BlueprintImplementableEvent, Category="Shooter", meta = (DisplayName = "On Death"))
	void BP_OnDeath();

	/** Called from the respawn timer to destroy this character and force the PC to respawn */
	void OnRespawn();

public:

	/** Returns the currently equipped weapon (may be null) */
	AShooterWeapon* GetCurrentWeapon() const { return CurrentWeapon; }

	/** Returns current HP as a 0..1 fraction of MaxHP */
	UFUNCTION(BlueprintPure, Category="Health")
	float GetHealthPercent() const { return MaxHP > 0.0f ? FMath::Clamp(CurrentHP / MaxHP, 0.0f, 1.0f) : 0.0f; }

	/** Captures HP, weapon ammo, and equipped weapon state for session-level persistence */
	FShooterCharacterSnapshot CaptureShooterSnapshot() const;

	/** Restores HP, weapon ammo, and equipped weapon state from a saved session snapshot */
	void RestoreShooterSnapshot(const FShooterCharacterSnapshot& InSnapshot);

	/** Returns true if the character is dead */
	bool IsDead() const;

	/** Sets the team ID for this character */
	void SetTeam(uint8 Team);
};
