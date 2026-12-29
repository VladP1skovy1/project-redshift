#include "Session/PlayerSessionStateSubsystem.h"
#include "Collectibles/Components/CollectiblesComponent.h"
#include "Combat/HealthComponent.h"
#include "Empty.h"
#include "EmptyPlayerController.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerStart.h"
#include "Inventory/Components/InventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Variant_Shooter/ShooterCharacter.h"
#include "Variant_Shooter/ShooterPlayerController.h"

UPlayerSessionStateSubsystem* UPlayerSessionStateSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	const UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	UGameInstance* GameInstance = World->GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UPlayerSessionStateSubsystem>() : nullptr;
}

void UPlayerSessionStateSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ClearSessionState();
}

void UPlayerSessionStateSubsystem::Deinitialize()
{
	ClearSessionState();
	Super::Deinitialize();
}

void UPlayerSessionStateSubsystem::SaveStateFromActor(AActor* PlayerActor)
{
	if (!PlayerActor)
	{
		UE_LOG(LogEmpty, Warning, TEXT("UPlayerSessionStateSubsystem::SaveStateFromActor called with null PlayerActor."));
		return;
	}

	if (const UInventoryComponent* InventoryComp = PlayerActor->FindComponentByClass<UInventoryComponent>())
	{
		Snapshot.bHasSavedInventory = true;
		Snapshot.InventoryCapacity = InventoryComp->GetCapacity();
		Snapshot.InventorySlots = InventoryComp->GetAllSlots();
	}

	if (const UCollectiblesComponent* CollectiblesComp = PlayerActor->FindComponentByClass<UCollectiblesComponent>())
	{
		Snapshot.bHasSavedCollectibles = true;
		Snapshot.CollectedEntries = CollectiblesComp->GetCollectedEntries();
	}

	// Preserve existing ShooterState if the current level uses a non-shooter AEmptyCharacter subclass.
	if (const AShooterCharacter* ShooterChar = Cast<AShooterCharacter>(PlayerActor))
	{
		Snapshot.ShooterState = ShooterChar->CaptureShooterSnapshot();
	}

	if (const UHealthComponent* HealthComp = PlayerActor->FindComponentByClass<UHealthComponent>())
	{
		Snapshot.bHasSavedHealthComponent = true;
		Snapshot.HealthComponentValue = HealthComp->GetHealth();
	}

	bHasPendingPlayerRestore = HasSavedSnapshot();

	UE_LOG(LogEmpty, Log, TEXT("Saved session state from '%s' (Inventory slots: %d, Collectibles: %d, ShooterState: %s)."),
		*GetNameSafe(PlayerActor),
		Snapshot.bHasSavedInventory ? Snapshot.InventorySlots.Num() : 0,
		Snapshot.bHasSavedCollectibles ? Snapshot.CollectedEntries.Num() : 0,
		Snapshot.ShooterState.bIsValid ? TEXT("yes") : TEXT("no"));
}

bool UPlayerSessionStateSubsystem::RestoreStateToActor(AActor* PlayerActor, bool bConsumePendingRestore)
{
	if (!PlayerActor || !HasSavedSnapshot())
	{
		return false;
	}

	bool bRestoredAnything = false;

	if (Snapshot.bHasSavedInventory)
	{
		if (UInventoryComponent* InventoryComp = PlayerActor->FindComponentByClass<UInventoryComponent>())
		{
			InventoryComp->RestoreSlotsSnapshot(Snapshot.InventorySlots, Snapshot.InventoryCapacity);
			bRestoredAnything = true;
		}
	}

	if (Snapshot.bHasSavedCollectibles)
	{
		if (UCollectiblesComponent* CollectiblesComp = PlayerActor->FindComponentByClass<UCollectiblesComponent>())
		{
			CollectiblesComp->RestoreCollectedSnapshot(Snapshot.CollectedEntries);
			bRestoredAnything = true;
		}
	}

	if (Snapshot.ShooterState.bIsValid)
	{
		if (AShooterCharacter* ShooterChar = Cast<AShooterCharacter>(PlayerActor))
		{
			ShooterChar->RestoreShooterSnapshot(Snapshot.ShooterState);
			bRestoredAnything = true;
		}
	}

	if (Snapshot.bHasSavedHealthComponent)
	{
		if (UHealthComponent* HealthComp = PlayerActor->FindComponentByClass<UHealthComponent>())
		{
			const float ClampedTarget = FMath::Clamp(Snapshot.HealthComponentValue, 1.0f, HealthComp->MaxHealth);
			const float CurrentHealth = HealthComp->GetHealth();
			if (ClampedTarget < CurrentHealth)
			{
				HealthComp->ApplyHealthDamage(CurrentHealth - ClampedTarget);
			}
			else if (ClampedTarget > CurrentHealth)
			{
				HealthComp->Heal(ClampedTarget - CurrentHealth);
			}
			bRestoredAnything = true;
		}
	}

	if (bConsumePendingRestore)
	{
		bHasPendingPlayerRestore = false;
	}

	if (bRestoredAnything)
	{
		UE_LOG(LogEmpty, Log, TEXT("Restored session state onto '%s' (Inventory slots: %d, Collectibles: %d, ShooterState: %s)."),
			*GetNameSafe(PlayerActor),
			Snapshot.bHasSavedInventory ? Snapshot.InventorySlots.Num() : 0,
			Snapshot.bHasSavedCollectibles ? Snapshot.CollectedEntries.Num() : 0,
			Snapshot.ShooterState.bIsValid ? TEXT("yes") : TEXT("no"));
	}

	return bRestoredAnything;
}

bool UPlayerSessionStateSubsystem::HasSavedSnapshot() const
{
	return Snapshot.bHasSavedInventory
		|| Snapshot.bHasSavedCollectibles
		|| Snapshot.ShooterState.bIsValid
		|| Snapshot.bHasSavedHealthComponent;
}

bool UPlayerSessionStateSubsystem::TravelToLevel(
	const TSoftObjectPtr<UWorld>& TargetLevel,
	AActor* PlayerActor,
	bool bSavePlayerState,
	const FLevelTravelSpawnOverride& SpawnOverride)
{
	if (TargetLevel.IsNull())
	{
		UE_LOG(LogEmpty, Warning, TEXT("UPlayerSessionStateSubsystem::TravelToLevel failed: TargetLevel is null."));
		return false;
	}

	UGameInstance* GameInstance = GetGameInstance();
	UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
	if (!World)
	{
		UE_LOG(LogEmpty, Warning, TEXT("UPlayerSessionStateSubsystem::TravelToLevel failed: No active UWorld."));
		return false;
	}

	AActor* ActorToSave = PlayerActor;
	APlayerController* LocalPC = UGameplayStatics::GetPlayerController(World, 0);
	if (!ActorToSave && LocalPC)
	{
		ActorToSave = LocalPC->GetPawn();
	}

	if (bSavePlayerState && ActorToSave)
	{
		SaveStateFromActor(ActorToSave);
	}

	SetPendingSpawnOverride(SpawnOverride);

	// Ensure no modal UI keeps cursor/input locked during transition.
	if (AEmptyPlayerController* EmptyPC = Cast<AEmptyPlayerController>(LocalPC))
	{
		EmptyPC->CloseActiveMenu();
		if (AShooterPlayerController* ShooterPC = Cast<AShooterPlayerController>(EmptyPC))
		{
			ShooterPC->CloseCraftingStation();
		}
	}

	UE_LOG(LogEmpty, Log, TEXT("Traveling to level '%s' (SavePlayerState: %s, CustomLocation: %s, PlayerStartTag: '%s')."),
		*TargetLevel.ToSoftObjectPath().ToString(),
		bSavePlayerState ? TEXT("true") : TEXT("false"),
		SpawnOverride.bUseCustomLocation ? *SpawnOverride.CustomLocation.ToCompactString() : TEXT("none"),
		*SpawnOverride.PlayerStartTag.ToString());

	UGameplayStatics::OpenLevelBySoftObjectPtr(World, TargetLevel, true);
	return true;
}

void UPlayerSessionStateSubsystem::SetPendingSpawnOverride(const FLevelTravelSpawnOverride& InSpawnOverride)
{
	PendingSpawnOverride = InSpawnOverride;
	bHasPendingSpawnOverride = InSpawnOverride.HasOverride();
}

AActor* UPlayerSessionStateSubsystem::FindPendingTaggedPlayerStart(UWorld* World, bool bConsume)
{
	if (!World || !bHasPendingSpawnOverride || PendingSpawnOverride.bUseCustomLocation || PendingSpawnOverride.PlayerStartTag.IsNone())
	{
		return nullptr;
	}

	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		APlayerStart* Candidate = *It;
		if (IsValid(Candidate) && Candidate->PlayerStartTag == PendingSpawnOverride.PlayerStartTag)
		{
			if (bConsume)
			{
				PendingSpawnOverride = FLevelTravelSpawnOverride();
				bHasPendingSpawnOverride = false;
			}
			return Candidate;
		}
	}

	UE_LOG(LogEmpty, Warning, TEXT("UPlayerSessionStateSubsystem::FindPendingTaggedPlayerStart - No PlayerStart found with tag '%s'."),
		*PendingSpawnOverride.PlayerStartTag.ToString());
	return nullptr;
}

bool UPlayerSessionStateSubsystem::ApplyPendingSpawnOverrideToActor(AActor* PlayerActor, bool bConsume)
{
	if (!PlayerActor || !HasPendingSpawnOverride())
	{
		return false;
	}

	FVector TargetLocation = PlayerActor->GetActorLocation();
	FRotator TargetRotation = PlayerActor->GetActorRotation();
	bool bApplyRotation = false;
	bool bHasDestination = false;

	if (PendingSpawnOverride.bUseCustomLocation)
	{
		TargetLocation = PendingSpawnOverride.CustomLocation;
		if (PendingSpawnOverride.bOverrideRotation)
		{
			TargetRotation = PendingSpawnOverride.CustomRotation;
			bApplyRotation = true;
		}
		bHasDestination = true;
	}
	else if (!PendingSpawnOverride.PlayerStartTag.IsNone())
	{
		if (AActor* TaggedStart = FindPendingTaggedPlayerStart(PlayerActor->GetWorld(), false))
		{
			TargetLocation = TaggedStart->GetActorLocation();
			TargetRotation = TaggedStart->GetActorRotation();
			bApplyRotation = true;
			bHasDestination = true;
		}
	}

	if (bConsume)
	{
		PendingSpawnOverride = FLevelTravelSpawnOverride();
		bHasPendingSpawnOverride = false;
	}

	if (!bHasDestination)
	{
		return false;
	}

	// Prefer TeleportTo for clean collision adjustment, falling back to direct teleport so arrival never silently fails.
	if (!PlayerActor->TeleportTo(TargetLocation, TargetRotation, false, true))
	{
		PlayerActor->SetActorLocationAndRotation(TargetLocation, TargetRotation, false, nullptr, ETeleportType::TeleportPhysics);
	}

	if (bApplyRotation)
	{
		if (APawn* Pawn = Cast<APawn>(PlayerActor))
		{
			if (AController* Controller = Pawn->GetController())
			{
				Controller->SetControlRotation(TargetRotation);
			}
		}
	}

	UE_LOG(LogEmpty, Log, TEXT("Applied travel spawn override to '%s' -> Location %s (OverrideRotation: %s)."),
		*GetNameSafe(PlayerActor),
		*TargetLocation.ToCompactString(),
		bApplyRotation ? *TargetRotation.ToCompactString() : TEXT("no"));

	return true;
}

void UPlayerSessionStateSubsystem::MarkTrailCompleted(FName TrailId)
{
	if (!TrailId.IsNone())
	{
		CompletedTrailIds.Add(TrailId);
	}
}

bool UPlayerSessionStateSubsystem::IsTrailCompleted(FName TrailId) const
{
	return !TrailId.IsNone() && CompletedTrailIds.Contains(TrailId);
}

void UPlayerSessionStateSubsystem::SyncCompletedTrailsToSet(TSet<FName>& OutCompletedTrailIds) const
{
	OutCompletedTrailIds.Append(CompletedTrailIds);
}

void UPlayerSessionStateSubsystem::ClearSessionState()
{
	Snapshot = FPlayerSessionSnapshot();
	bHasPendingPlayerRestore = false;
	CompletedTrailIds.Reset();
	PendingSpawnOverride = FLevelTravelSpawnOverride();
	bHasPendingSpawnOverride = false;
}
