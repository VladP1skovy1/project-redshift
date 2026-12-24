// Copyright Epic Games, Inc. All Rights Reserved.

#include "EmptyPlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "EmptyCameraManager.h"
#include "EmptyCharacter.h"
#include "Blueprint/UserWidget.h"
#include "Collectibles/Components/CollectiblesComponent.h"
#include "Collectibles/UI/CollectiblesMenuWidget.h"
#include "Empty.h"
#include "Interaction/InteractionComponent.h"
#include "Inventory/Components/InventoryComponent.h"
#include "Inventory/UI/InteractionPromptWidget.h"
#include "Inventory/UI/InventoryHUDWidget.h"
#include "Inventory/World/StorageContainerActor.h"
#include "Widgets/Input/SVirtualJoystick.h"

AEmptyPlayerController::AEmptyPlayerController()
{
	// set the player camera manager class
	PlayerCameraManagerClass = AEmptyCameraManager::StaticClass();
}

void AEmptyPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalPlayerController())
	{
		if (ShouldUseTouchControls())
		{
			MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);
			if (MobileControlsWidget)
			{
				MobileControlsWidget->AddToPlayerScreen(0);
			}
			else
			{
				UE_LOG(LogEmpty, Error, TEXT("Could not spawn mobile controls widget."));
			}
		}

		InitializePlayerUI();
		BindPromptToPawn(GetPawn());
	}
}

void AEmptyPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (IsLocalPlayerController())
	{
		BindPromptToPawn(InPawn);
	}
}

void AEmptyPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (IsInventoryOpen() && ActiveStorageActor.IsValid())
	{
		const APawn* ControlledPawn = GetPawn();
		const float MaxDistSq = FMath::Square(ActiveStorageActor->GetMaxOpenDistance());
		if (!ControlledPawn || FVector::DistSquared(ControlledPawn->GetActorLocation(), ActiveStorageActor->GetActorLocation()) > MaxDistSq)
		{
			CloseInventory();
		}
	}
	else if (IsInventoryOpen() && ActiveStorageActor.IsStale())
	{
		// Storage actor was destroyed while open.
		CloseInventory();
	}
}

void AEmptyPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}

		if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent))
		{
			if (ToggleInventoryAction)
			{
				EnhancedInputComponent->BindAction(
					ToggleInventoryAction,
					ETriggerEvent::Started,
					this,
					&AEmptyPlayerController::ToggleInventory);
			}

			if (ToggleCollectiblesAction)
			{
				EnhancedInputComponent->BindAction(
					ToggleCollectiblesAction,
					ETriggerEvent::Started,
					this,
					&AEmptyPlayerController::ToggleCollectiblesMenu);
			}
		}
	}
}

bool AEmptyPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void AEmptyPlayerController::InitializePlayerUI()
{
	if (InteractionPromptWidgetClass && !InteractionPromptWidget)
	{
		InteractionPromptWidget = CreateWidget<UInteractionPromptWidget>(this, InteractionPromptWidgetClass);
		if (InteractionPromptWidget)
		{
			InteractionPromptWidget->AddToViewport(5);
		}
	}

	if (InventoryHUDWidgetClass && !InventoryHUDWidget)
	{
		InventoryHUDWidget = CreateWidget<UInventoryHUDWidget>(this, InventoryHUDWidgetClass);
		if (InventoryHUDWidget)
		{
			InventoryHUDWidget->AddToViewport(10);
			InventoryHUDWidget->HideInventory();
			InventoryHUDWidget->OnCloseRequested.AddDynamic(this, &AEmptyPlayerController::HandleMenuCloseRequested);
			InventoryHUDWidget->OnItemDropRequested.AddDynamic(this, &AEmptyPlayerController::HandleItemDropRequested);
		}
	}

	if (CollectiblesMenuWidgetClass && !CollectiblesMenuWidget)
	{
		CollectiblesMenuWidget = CreateWidget<UCollectiblesMenuWidget>(this, CollectiblesMenuWidgetClass);
		if (CollectiblesMenuWidget)
		{
			CollectiblesMenuWidget->AddToViewport(10);
			CollectiblesMenuWidget->HideMenu();
			CollectiblesMenuWidget->OnCloseRequested.AddDynamic(this, &AEmptyPlayerController::HandleMenuCloseRequested);
		}
	}
}

void AEmptyPlayerController::BindPromptToPawn(APawn* InPawn)
{
	if (!InteractionPromptWidget)
	{
		return;
	}

	UInteractionComponent* InteractionComp = InPawn ? InPawn->FindComponentByClass<UInteractionComponent>() : nullptr;
	if (InteractionComp)
	{
		InteractionPromptWidget->BindToInteractionComponent(InteractionComp);
	}
	else
	{
		InteractionPromptWidget->UnbindInteractionComponent();
	}
}

void AEmptyPlayerController::ToggleInventory()
{
	if (IsInventoryOpen())
	{
		CloseInventory();
	}
	else
	{
		OpenPlayerInventory();
	}
}

void AEmptyPlayerController::OpenPlayerInventory()
{
	UInventoryComponent* PlayerInventory = GetPlayerInventoryComponent();
	if (!PlayerInventory)
	{
		return;
	}

	if (!InventoryHUDWidget)
	{
		InitializePlayerUI();
	}

	if (!InventoryHUDWidget)
	{
		UE_LOG(LogEmpty, Warning, TEXT("AEmptyPlayerController::OpenPlayerInventory - InventoryHUDWidgetClass is not assigned."));
		return;
	}

	HideAllMenuWidgets();
	ActiveStorageActor.Reset();
	InventoryHUDWidget->ShowPlayerInventory(PlayerInventory);
	ActiveMenu = EActivePlayerMenu::Inventory;
	SetMenuInputMode(true, InventoryHUDWidget);
}

void AEmptyPlayerController::OpenStorage(AStorageContainerActor* StorageActor)
{
	if (!StorageActor || !StorageActor->GetInventoryComponent())
	{
		return;
	}

	UInventoryComponent* PlayerInventory = GetPlayerInventoryComponent();
	if (!PlayerInventory)
	{
		return;
	}

	if (!InventoryHUDWidget)
	{
		InitializePlayerUI();
	}

	if (!InventoryHUDWidget)
	{
		UE_LOG(LogEmpty, Warning, TEXT("AEmptyPlayerController::OpenStorage - InventoryHUDWidgetClass is not assigned."));
		return;
	}

	HideAllMenuWidgets();
	ActiveStorageActor = StorageActor;
	InventoryHUDWidget->ShowStorageInventory(PlayerInventory, StorageActor->GetInventoryComponent());
	ActiveMenu = EActivePlayerMenu::Inventory;
	SetMenuInputMode(true, InventoryHUDWidget);
}

void AEmptyPlayerController::CloseInventory()
{
	if (IsInventoryOpen())
	{
		CloseActiveMenu();
	}
}

void AEmptyPlayerController::ToggleCollectiblesMenu()
{
	if (IsCollectiblesMenuOpen())
	{
		CloseCollectiblesMenu();
	}
	else
	{
		OpenCollectiblesMenu(nullptr);
	}
}

void AEmptyPlayerController::OpenCollectiblesMenu(const UCollectibleDefinition* InitialSelection)
{
	UCollectiblesComponent* PlayerCollectibles = GetPlayerCollectiblesComponent();
	if (!PlayerCollectibles)
	{
		return;
	}

	if (!CollectiblesMenuWidget)
	{
		InitializePlayerUI();
	}

	if (!CollectiblesMenuWidget)
	{
		UE_LOG(LogEmpty, Warning, TEXT("AEmptyPlayerController::OpenCollectiblesMenu - CollectiblesMenuWidgetClass is not assigned."));
		return;
	}

	HideAllMenuWidgets();
	CollectiblesMenuWidget->ShowMenu(PlayerCollectibles, InitialSelection);
	ActiveMenu = EActivePlayerMenu::Collectibles;
	SetMenuInputMode(true, CollectiblesMenuWidget);
}

void AEmptyPlayerController::CloseCollectiblesMenu()
{
	if (IsCollectiblesMenuOpen())
	{
		CloseActiveMenu();
	}
}

void AEmptyPlayerController::CloseActiveMenu()
{
	if (ActiveMenu == EActivePlayerMenu::None)
	{
		return;
	}

	HideAllMenuWidgets();
	ActiveMenu = EActivePlayerMenu::None;
	SetMenuInputMode(false, nullptr);
}

void AEmptyPlayerController::HideAllMenuWidgets()
{
	ActiveStorageActor.Reset();

	if (InventoryHUDWidget)
	{
		InventoryHUDWidget->HideInventory();
	}

	if (CollectiblesMenuWidget)
	{
		CollectiblesMenuWidget->HideMenu();
	}
}

void AEmptyPlayerController::SetMenuInputMode(bool bOpen, UUserWidget* FocusedWidget)
{
	if (InteractionPromptWidget)
	{
		InteractionPromptWidget->SetPromptSuppressed(bOpen);
	}

	if (bOpen)
	{
		FInputModeGameAndUI InputMode;
		if (FocusedWidget)
		{
			InputMode.SetWidgetToFocus(FocusedWidget->TakeWidget());
		}
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);

		SetInputMode(InputMode);
		SetShowMouseCursor(true);
		ResetIgnoreLookInput();
		ResetIgnoreMoveInput();
		SetIgnoreLookInput(true);
		SetIgnoreMoveInput(true);
	}
	else
	{
		FInputModeGameOnly InputMode;
		SetInputMode(InputMode);
		SetShowMouseCursor(false);
		ResetIgnoreLookInput();
		ResetIgnoreMoveInput();
	}
}

UInventoryComponent* AEmptyPlayerController::GetPlayerInventoryComponent() const
{
	const APawn* ControlledPawn = GetPawn();
	return ControlledPawn ? ControlledPawn->FindComponentByClass<UInventoryComponent>() : nullptr;
}

UCollectiblesComponent* AEmptyPlayerController::GetPlayerCollectiblesComponent() const
{
	const APawn* ControlledPawn = GetPawn();
	return ControlledPawn ? ControlledPawn->FindComponentByClass<UCollectiblesComponent>() : nullptr;
}

void AEmptyPlayerController::HandleMenuCloseRequested()
{
	CloseActiveMenu();
}

void AEmptyPlayerController::HandleItemDropRequested(UInventoryComponent* SourceInventory, int32 SlotIndex, int32 Quantity)
{
	if (AEmptyCharacter* EmptyCharacter = Cast<AEmptyCharacter>(GetPawn()))
	{
		EmptyCharacter->DropItemFromInventory(SourceInventory, SlotIndex, Quantity);
	}
}
