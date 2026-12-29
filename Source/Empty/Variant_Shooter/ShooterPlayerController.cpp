// Copyright Epic Games, Inc. All Rights Reserved.


#include "Variant_Shooter/ShooterPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerStart.h"
#include "ShooterCharacter.h"
#include "ShooterBulletCounterUI.h"
#include "ShooterWeapon.h"
#include "Empty.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "Crafting/CraftingStation.h"
#include "Crafting/UI/CraftingScreenWidget.h"
#include "Inventory/Components/InventoryComponent.h"
#include "Inventory/UI/InteractionPromptWidget.h"

void AShooterPlayerController::BeginPlay()
{
	Super::BeginPlay();
}

void AShooterPlayerController::SetupInputComponent()
{
	// the base class adds the input mapping contexts, touch controls and the inventory key
	Super::SetupInputComponent();

	// only for local player controllers
	if (IsLocalPlayerController())
	{
		// create the bullet counter widget and add it to the screen
		BulletCounterUI = CreateWidget<UShooterBulletCounterUI>(this, BulletCounterUIClass);

		if (BulletCounterUI)
		{
			BulletCounterUI->AddToPlayerScreen(0);
		}
		else
		{
			UE_LOG(LogEmpty, Error, TEXT("Could not spawn bullet counter widget."));
		}
	}
}

void AShooterPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// subscribe to the pawn's OnDestroyed delegate
	InPawn->OnDestroyed.AddDynamic(this, &AShooterPlayerController::OnPawnDestroyed);

	// is this a shooter character?
	if (AShooterCharacter* ShooterCharacter = Cast<AShooterCharacter>(InPawn))
	{
		// add the player tag
		ShooterCharacter->Tags.Add(PlayerPawnTag);

		// set the team
		ShooterCharacter->SetTeam(TeamByte);

		// subscribe to the pawn's delegates
		ShooterCharacter->OnBulletCountUpdated.AddDynamic(this, &AShooterPlayerController::OnBulletCountUpdated);
		ShooterCharacter->OnDamaged.AddDynamic(this, &AShooterPlayerController::OnPawnDamaged);
		ShooterCharacter->OnAimDownSightsChanged.AddDynamic(this, &AShooterPlayerController::OnPawnAimDownSightsChanged);

		// force update the life bar and bullet counter (reflecting any restored session state)
		ShooterCharacter->OnDamaged.Broadcast(ShooterCharacter->GetHealthPercent());
		if (const AShooterWeapon* EquippedWeapon = ShooterCharacter->GetCurrentWeapon())
		{
			ShooterCharacter->OnBulletCountUpdated.Broadcast(EquippedWeapon->GetMagazineSize(), EquippedWeapon->GetBulletCount());
		}
		else
		{
			ShooterCharacter->OnBulletCountUpdated.Broadcast(0, 0);
		}
	}
}

void AShooterPlayerController::OnPawnDestroyed(AActor* DestroyedActor)
{
	CloseCraftingStation();

	// reset the bullet counter HUD
	if (IsValid(BulletCounterUI))
	{
		BulletCounterUI->BP_UpdateBulletCounter(0, 0);
		BulletCounterUI->BP_UpdateAmmoText(0, 0, 0);
		BulletCounterUI->BP_AimDownSightsChanged(false);
	}

	if (TeamByte < TeamTags.Num())
	{
		// find the player start
		TArray<AActor*> ActorList;
		UGameplayStatics::GetAllActorsOfClassWithTag(GetWorld(), APlayerStart::StaticClass(), TeamTags[TeamByte], ActorList);

		if (ActorList.Num() > 0)
		{
			// select a random player start
			AActor* RandomPlayerStart = ActorList[FMath::RandRange(0, ActorList.Num() - 1)];

			// spawn a character at the player start
			const FTransform SpawnTransform = RandomPlayerStart->GetActorTransform();

			if (AShooterCharacter* RespawnedCharacter = GetWorld()->SpawnActor<AShooterCharacter>(CharacterClass, SpawnTransform))
			{
				// possess the character
				Possess(RespawnedCharacter);
			}
		}
	}
}

void AShooterPlayerController::OnBulletCountUpdated(int32 MagazineSize, int32 Bullets)
{
	// update the UI
	if (BulletCounterUI)
	{
		BulletCounterUI->BP_UpdateBulletCounter(MagazineSize, Bullets);

		// numeric version, including the reserve ammo of the current weapon
		int32 Reserve = 0;

		if (const AShooterCharacter* ShooterCharacter = Cast<AShooterCharacter>(GetPawn()))
		{
			if (const AShooterWeapon* Weapon = ShooterCharacter->GetCurrentWeapon())
			{
				Reserve = Weapon->GetReserveAmmo();
			}
		}

		BulletCounterUI->BP_UpdateAmmoText(Bullets, MagazineSize, Reserve);
	}
}

void AShooterPlayerController::OnPawnAimDownSightsChanged(bool bAiming)
{
	if (IsValid(BulletCounterUI))
	{
		BulletCounterUI->BP_AimDownSightsChanged(bAiming);
	}
}

void AShooterPlayerController::OnPawnDamaged(float LifePercent)
{
	if (IsValid(BulletCounterUI))
	{
		BulletCounterUI->BP_Damaged(LifePercent);
	}
}


void AShooterPlayerController::SetTeam(uint8 Team)
{
	TeamByte = Team;

	// if we already have a pawn, set its team
	if (AShooterCharacter* ShooterCharacter = Cast<AShooterCharacter>(GetPawn()))
	{
		ShooterCharacter->SetTeam(Team);
	}
}

void AShooterPlayerController::OpenCraftingStation(ACraftingStation* Station)
{
	if (!Station || !IsLocalPlayerController() || IsCraftingOpen())
	{
		return;
	}

	if (!CraftingScreenClass)
	{
		UE_LOG(LogEmpty, Warning, TEXT("%s: Crafting Screen Class is not set, the crafting station cannot be opened."), *GetName());
		return;
	}

	UInventoryComponent* PlayerInventory = GetPawn() ? GetPawn()->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (!PlayerInventory)
	{
		return;
	}

	if (IsAnyMenuOpen())
	{
		CloseActiveMenu();
	}

	if (!CraftingScreen)
	{
		CraftingScreen = CreateWidget<UCraftingScreenWidget>(this, CraftingScreenClass);
		if (!CraftingScreen)
		{
			return;
		}

		CraftingScreen->AddToViewport(10);
		CraftingScreen->OnCloseRequested.AddDynamic(this, &AShooterPlayerController::HandleCraftingCloseRequested);
	}

	ActiveCraftingStation = Station;
	CraftingScreen->SetVisibility(ESlateVisibility::Visible);
	CraftingScreen->OpenForStation(Station, PlayerInventory);
	SetCraftingInputMode(true);
}

void AShooterPlayerController::CloseCraftingStation()
{
	if (!ActiveCraftingStation.IsValid() && !(CraftingScreen && CraftingScreen->IsVisible()))
	{
		return;
	}

	ActiveCraftingStation.Reset();

	if (CraftingScreen)
	{
		CraftingScreen->CloseScreen();
		CraftingScreen->SetVisibility(ESlateVisibility::Collapsed);
	}

	SetCraftingInputMode(false);
}

void AShooterPlayerController::HandleCraftingCloseRequested()
{
	CloseCraftingStation();
}

void AShooterPlayerController::SetCraftingInputMode(bool bOpen)
{
	if (InteractionPromptWidget)
	{
		InteractionPromptWidget->SetPromptSuppressed(bOpen);
	}

	if (bOpen)
	{
		FInputModeGameAndUI InputMode;
		if (CraftingScreen)
		{
			InputMode.SetWidgetToFocus(CraftingScreen->TakeWidget());
		}
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);

		SetInputMode(InputMode);
		SetShowMouseCursor(true);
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
