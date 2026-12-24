// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "EmptyPlayerController.generated.h"

class UInputAction;
class UInputMappingContext;
class UUserWidget;
class UInventoryComponent;
class UInventoryHUDWidget;
class UInteractionPromptWidget;
class UCollectibleDefinition;
class UCollectiblesComponent;
class UCollectiblesMenuWidget;
class AStorageContainerActor;

/** Tracks which mutually exclusive full-screen/overlay menu is currently open. */
UENUM(BlueprintType)
enum class EActivePlayerMenu : uint8
{
	None,
	Inventory,
	Collectibles
};

/**
 *  Simple first person Player Controller
 *  Manages the input mapping context and coordinates gameplay UI menus (Inventory, Storage, Collectibles).
 *  Overrides the Player Camera Manager class.
 */
UCLASS(abstract, config="Game")
class EMPTY_API AEmptyPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:

	/** Constructor */
	AEmptyPlayerController();

	/** Toggles the player inventory screen open/closed (or closes an open storage screen). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void ToggleInventory();

	/** Opens the player inventory screen without a storage container. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void OpenPlayerInventory();

	/** Opens a world storage container alongside the player inventory. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	virtual void OpenStorage(AStorageContainerActor* StorageActor);

	/** Closes any open inventory or storage UI and restores gameplay input mode. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void CloseInventory();

	/** Toggles the full-screen collectibles menu open/closed. */
	UFUNCTION(BlueprintCallable, Category = "Collectibles")
	void ToggleCollectiblesMenu();

	/** Opens the full-screen collectibles menu, optionally selecting InitialSelection. */
	UFUNCTION(BlueprintCallable, Category = "Collectibles")
	void OpenCollectiblesMenu(const UCollectibleDefinition* InitialSelection = nullptr);

	/** Closes the collectibles menu and restores gameplay input mode. */
	UFUNCTION(BlueprintCallable, Category = "Collectibles")
	void CloseCollectiblesMenu();

	/** Closes whichever menu is currently open and restores gameplay input mode. */
	UFUNCTION(BlueprintCallable, Category = "UI")
	void CloseActiveMenu();

	/** Returns true while the inventory or storage UI is open. */
	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool IsInventoryOpen() const { return ActiveMenu == EActivePlayerMenu::Inventory; }

	/** Returns true while the collectibles menu is open. */
	UFUNCTION(BlueprintPure, Category = "Collectibles")
	bool IsCollectiblesMenuOpen() const { return ActiveMenu == EActivePlayerMenu::Collectibles; }

	/** Returns true while any modal player menu (Inventory, Storage, Collectibles) is open. */
	UFUNCTION(BlueprintPure, Category = "UI")
	bool IsAnyMenuOpen() const { return ActiveMenu != EActivePlayerMenu::None; }

protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Input action to toggle the player inventory (e.g. Tab / I) */
	UPROPERTY(EditAnywhere, Category = "Input|Inventory")
	TObjectPtr<UInputAction> ToggleInventoryAction;

	/** Input action to toggle the collectibles menu (e.g. J) */
	UPROPERTY(EditAnywhere, Category = "Input|Collectibles")
	TObjectPtr<UInputAction> ToggleCollectiblesAction;

	/** Widget Blueprint class for the root inventory & storage screen overlay */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|UI")
	TSubclassOf<UInventoryHUDWidget> InventoryHUDWidgetClass;

	/** Widget Blueprint class for the crosshair interaction prompt */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|UI")
	TSubclassOf<UInteractionPromptWidget> InteractionPromptWidgetClass;

	/** Widget Blueprint class for the full-screen 3-panel collectibles menu */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Collectibles|UI")
	TSubclassOf<UCollectiblesMenuWidget> CollectiblesMenuWidgetClass;

	/** Spawned inventory overlay widget instance */
	UPROPERTY(Transient)
	TObjectPtr<UInventoryHUDWidget> InventoryHUDWidget;

	/** Spawned interaction prompt widget instance */
	UPROPERTY(Transient)
	TObjectPtr<UInteractionPromptWidget> InteractionPromptWidget;

	/** Spawned collectibles menu widget instance */
	UPROPERTY(Transient)
	TObjectPtr<UCollectiblesMenuWidget> CollectiblesMenuWidget;

	/** Storage container currently open in the UI, if any */
	TWeakObjectPtr<AStorageContainerActor> ActiveStorageActor;

	/** Tracks which player menu is currently active */
	EActivePlayerMenu ActiveMenu = EActivePlayerMenu::None;

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Rebinds HUD interaction prompt when possessing a new pawn */
	virtual void OnPossess(APawn* InPawn) override;

	/** Auto-closes open storage containers if the player moves out of range */
	virtual void PlayerTick(float DeltaTime) override;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

private:

	/** Creates HUD and menu widgets once for local players */
	void InitializePlayerUI();

	/** Binds InteractionPromptWidget to the possessed pawn's UInteractionComponent */
	void BindPromptToPawn(APawn* InPawn);

	/** Switches between gameplay input mode and menu UI input mode */
	void SetMenuInputMode(bool bOpen, UUserWidget* FocusedWidget = nullptr);

	/** Hides all active menu widgets without changing input mode (used when switching menus) */
	void HideAllMenuWidgets();

	/** Returns the possessed character's inventory component, or nullptr */
	UInventoryComponent* GetPlayerInventoryComponent() const;

	/** Returns the possessed character's collectibles component, or nullptr */
	UCollectiblesComponent* GetPlayerCollectiblesComponent() const;

	UFUNCTION()
	void HandleMenuCloseRequested();

	UFUNCTION()
	void HandleItemDropRequested(UInventoryComponent* SourceInventory, int32 SlotIndex, int32 Quantity);
};
