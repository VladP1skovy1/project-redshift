// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EmptyPlayerController.h"
#include "ShooterPlayerController.generated.h"

class UInputMappingContext;
class AShooterCharacter;
class UShooterBulletCounterUI;
class UCraftingScreenWidget;
class ACraftingStation;

/**
 *  Simple PlayerController for a first person shooter game
 *  Manages input mappings
 *  Respawns the player pawn when it's destroyed
 */
UCLASS(abstract, config="Game")
class EMPTY_API AShooterPlayerController : public AEmptyPlayerController
{
	GENERATED_BODY()
	
protected:

	// Input mapping contexts, touch controls, the inventory screen and the interaction prompt
	// are handled by AEmptyPlayerController (the inventory branch)

	/** Character class to respawn when the possessed pawn is destroyed */
	UPROPERTY(EditAnywhere, Category="Shooter|Respawn")
	TSubclassOf<AShooterCharacter> CharacterClass;

	/** Type of bullet counter UI widget to spawn */
	UPROPERTY(EditAnywhere, Category="Shooter|UI")
	TSubclassOf<UShooterBulletCounterUI> BulletCounterUIClass;

	/** Tag to grant the possessed pawn to flag it as the player */
	UPROPERTY(EditAnywhere, Category="Shooter|Player")
	FName PlayerPawnTag = FName("Player");

	/** Pointer to the bullet counter UI widget */
	UPROPERTY()
	TObjectPtr<UShooterBulletCounterUI> BulletCounterUI;

	/** Team ID for this player */
	uint8 TeamByte = 0;

	/** Tags that identify each team for PlayerStart selection upon respawning */
	UPROPERTY(EditAnywhere, Category="Shooter|Team")
	TArray<FName> TeamTags;

	UPROPERTY(EditAnywhere, Category="Crafting|UI")
	TSubclassOf<UCraftingScreenWidget> CraftingScreenClass;

	UPROPERTY(Transient)
	TObjectPtr<UCraftingScreenWidget> CraftingScreen;

	TWeakObjectPtr<ACraftingStation> ActiveCraftingStation;

protected:

	/** Gameplay Initialization */
	virtual void BeginPlay() override;

	/** Initialize input bindings */
	virtual void SetupInputComponent() override;

	/** Pawn initialization */
	virtual void OnPossess(APawn* InPawn) override;

	/** Called if the possessed pawn is destroyed */
	UFUNCTION()
	void OnPawnDestroyed(AActor* DestroyedActor);

	/** Called when the bullet count on the possessed pawn is updated */
	UFUNCTION()
	void OnBulletCountUpdated(int32 MagazineSize, int32 Bullets);

	/** Called when the possessed pawn is damaged */
	UFUNCTION()
	void OnPawnDamaged(float LifePercent);

	/** Called when the possessed pawn starts / stops aiming down sights */
	UFUNCTION()
	void OnPawnAimDownSightsChanged(bool bAiming);

public:

	/** Assigns a team ID to this player */
	void SetTeam(uint8 Team);

	UFUNCTION(BlueprintCallable, Category="Crafting")
	void OpenCraftingStation(ACraftingStation* Station);

	UFUNCTION(BlueprintCallable, Category="Crafting")
	void CloseCraftingStation();

	UFUNCTION(BlueprintPure, Category="Crafting")
	bool IsCraftingOpen() const { return ActiveCraftingStation.IsValid(); }

	UFUNCTION(BlueprintPure, Category="Crafting")
	UCraftingScreenWidget* GetCraftingScreen() const { return CraftingScreen; }

protected:

	UFUNCTION()
	void HandleCraftingCloseRequested();

	void SetCraftingInputMode(bool bOpen);
};
