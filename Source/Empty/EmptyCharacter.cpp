// Copyright Epic Games, Inc. All Rights Reserved.

#include "EmptyCharacter.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Collectibles/Components/CollectiblesComponent.h"
#include "Interaction/InteractionComponent.h"
#include "Inventory/Components/InventoryComponent.h"
#include "Inventory/World/WorldItemActor.h"
#include "Session/PlayerSessionStateSubsystem.h"
#include "Empty.h"

AEmptyCharacter::AEmptyCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(55.f, 96.0f);
	
	// Create the first person mesh that will be viewed only by this character's owner
	FirstPersonMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("First Person Mesh"));

	FirstPersonMesh->SetupAttachment(GetMesh());
	FirstPersonMesh->SetOnlyOwnerSee(true);
	FirstPersonMesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	FirstPersonMesh->SetCollisionProfileName(FName("NoCollision"));

	// Create the Camera Component	
	FirstPersonCameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("First Person Camera"));
	FirstPersonCameraComponent->SetupAttachment(FirstPersonMesh, FName("head"));
	FirstPersonCameraComponent->SetRelativeLocationAndRotation(FVector(-2.8f, 5.89f, 0.0f), FRotator(0.0f, 90.0f, -90.0f));
	FirstPersonCameraComponent->bUsePawnControlRotation = true;
	FirstPersonCameraComponent->bEnableFirstPersonFieldOfView = true;
	FirstPersonCameraComponent->bEnableFirstPersonScale = true;
	FirstPersonCameraComponent->FirstPersonFieldOfView = 70.0f;
	FirstPersonCameraComponent->FirstPersonScale = 0.6f;

	// configure the character comps
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;

	GetCapsuleComponent()->SetCapsuleSize(34.0f, 96.0f);

	// Configure character movement
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	GetCharacterMovement()->AirControl = 0.5f;

	// Create inventory and interaction components
	InventoryComponent = CreateDefaultSubobject<UInventoryComponent>(TEXT("InventoryComponent"));
	InventoryComponent->SetInventoryName(NSLOCTEXT("Inventory", "PlayerInventoryName", "Inventory"));

	InteractionComponent = CreateDefaultSubobject<UInteractionComponent>(TEXT("InteractionComponent"));

	CollectiblesComponent = CreateDefaultSubobject<UCollectiblesComponent>(TEXT("CollectiblesComponent"));

	WorldItemActorClass = AWorldItemActor::StaticClass();
}

void AEmptyCharacter::BeginPlay()
{
	Super::BeginPlay();

	bCharacterBeginPlayCompleted = true;
	if (IsReadyForSessionRestore() && IsPlayerControlled())
	{
		TryRestoreSessionState();
	}
}

void AEmptyCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	if (IsReadyForSessionRestore() && IsPlayerControlled())
	{
		TryRestoreSessionState();
	}
}

void AEmptyCharacter::TryRestoreSessionState()
{
	if (bHasAttemptedSessionRestore || !IsPlayerControlled())
	{
		return;
	}

	bHasAttemptedSessionRestore = true;

	if (UPlayerSessionStateSubsystem* SessionSubsystem = UPlayerSessionStateSubsystem::Get(this))
	{
		if (SessionSubsystem->HasPendingPlayerRestore())
		{
			SessionSubsystem->RestoreStateToActor(this, true);
		}

		if (SessionSubsystem->HasPendingSpawnOverride())
		{
			SessionSubsystem->ApplyPendingSpawnOverrideToActor(this, true);
		}
	}
}

void AEmptyCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{	
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AEmptyCharacter::DoJumpStart);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AEmptyCharacter::DoJumpEnd);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AEmptyCharacter::MoveInput);

		// Looking/Aiming
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AEmptyCharacter::LookInput);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AEmptyCharacter::LookInput);

		// Interacting
		if (InteractAction)
		{
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &AEmptyCharacter::DoInteract);
		}
	}
	else
	{
		UE_LOG(LogEmpty, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}


void AEmptyCharacter::MoveInput(const FInputActionValue& Value)
{
	// get the Vector2D move axis
	FVector2D MovementVector = Value.Get<FVector2D>();

	// pass the axis values to the move input
	DoMove(MovementVector.X, MovementVector.Y);

}

void AEmptyCharacter::LookInput(const FInputActionValue& Value)
{
	// get the Vector2D look axis
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// pass the axis values to the aim input
	DoAim(LookAxisVector.X, LookAxisVector.Y);

}

void AEmptyCharacter::DoAim(float Yaw, float Pitch)
{
	if (GetController())
	{
		// pass the rotation inputs
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AEmptyCharacter::DoMove(float Right, float Forward)
{
	if (GetController())
	{
		// pass the move inputs
		AddMovementInput(GetActorRightVector(), Right);
		AddMovementInput(GetActorForwardVector(), Forward);
	}
}

void AEmptyCharacter::DoJumpStart()
{
	// pass Jump to the character
	Jump();
}

void AEmptyCharacter::DoJumpEnd()
{
	// pass StopJumping to the character
	StopJumping();
}

void AEmptyCharacter::DoInteract()
{
	if (InteractionComponent)
	{
		InteractionComponent->TryInteract();
	}
}

AWorldItemActor* AEmptyCharacter::DropItemFromInventory(UInventoryComponent* SourceInventory, int32 SlotIndex, int32 Quantity)
{
	if (!SourceInventory)
	{
		return nullptr;
	}

	const FInventoryItem DroppedItem = SourceInventory->RemoveFromSlot(SlotIndex, Quantity);
	if (!DroppedItem.IsValid())
	{
		return nullptr;
	}

	// Calculate a wall-safe drop point in front of the player's camera.
	const FVector CameraLocation = FirstPersonCameraComponent
		? FirstPersonCameraComponent->GetComponentLocation()
		: GetActorLocation() + FVector(0.0f, 0.0f, BaseEyeHeight);
	const FVector Forward = FirstPersonCameraComponent
		? FirstPersonCameraComponent->GetForwardVector()
		: GetActorForwardVector();

	FVector SpawnLocation = CameraLocation + (Forward * DropDistance);

	if (UWorld* World = GetWorld())
	{
		FHitResult HitResult;
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(InventoryDropTrace), false, this);
		if (World->LineTraceSingleByChannel(HitResult, CameraLocation, SpawnLocation, ECC_Visibility, QueryParams))
		{
			constexpr float WallPullback = 25.0f;
			SpawnLocation = HitResult.Location - (Forward * WallPullback);
		}
	}

	const FTransform SpawnTransform(GetActorRotation(), SpawnLocation);
	const FVector LaunchVelocity = (Forward * DropThrowSpeed) + FVector(0.0f, 0.0f, 60.0f);

	return AWorldItemActor::SpawnWorldItem(this, WorldItemActorClass, DroppedItem, SpawnTransform, LaunchVelocity);
}

AWorldItemActor* AEmptyCharacter::DropItemFromSlot(int32 SlotIndex, int32 Quantity)
{
	return DropItemFromInventory(InventoryComponent, SlotIndex, Quantity);
}
