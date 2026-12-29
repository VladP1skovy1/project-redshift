#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Collectibles/Components/CollectiblesComponent.h"
#include "Collectibles/Data/CollectibleDefinition.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerStart.h"
#include "Interaction/InteractableInterface.h"
#include "Inventory/Components/InventoryComponent.h"
#include "Inventory/Data/ItemDefinition.h"
#include "Session/PlayerSessionStateSubsystem.h"
#include "Travel/LevelPortalActor.h"

namespace SessionTestHelpers
{
	UItemDefinition* CreateTestItemDef(const FName Id, const FString& Name, int32 MaxStackSize)
	{
		UItemDefinition* Def = NewObject<UItemDefinition>(GetTransientPackage());
		Def->ItemId = Id;
		Def->DisplayName = FText::FromString(Name);
		Def->MaxStackSize = MaxStackSize;
		return Def;
	}

	UCollectibleDefinition* CreateTestCollectibleDef(const FName Id, const FString& Name)
	{
		UCollectibleDefinition* Def = NewObject<UCollectibleDefinition>(GetTransientPackage());
		Def->CollectibleId = Id;
		Def->DisplayName = FText::FromString(Name);
		Def->ContentText = FText::FromString(TEXT("Test Content"));
		Def->MetadataText = FText::FromString(TEXT("Test Metadata"));
		return Def;
	}

	UPlayerSessionStateSubsystem* CreateTestSubsystem()
	{
		UGameInstance* TestGameInstance = NewObject<UGameInstance>(GetTransientPackage());
		return NewObject<UPlayerSessionStateSubsystem>(TestGameInstance);
	}

	AActor* CreateDummyPlayerActor(UInventoryComponent*& OutInventory, UCollectiblesComponent*& OutCollectibles)
	{
		AActor* Actor = NewObject<AActor>(GetTransientPackage());
		OutInventory = NewObject<UInventoryComponent>(Actor);
		OutInventory->InitializeCapacity(10);
		Actor->AddInstanceComponent(OutInventory);

		OutCollectibles = NewObject<UCollectiblesComponent>(Actor);
		Actor->AddInstanceComponent(OutCollectibles);
		return Actor;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSessionInventoryAndCollectiblesPersistenceTest,
	"Empty.Session.InventoryAndCollectiblesPersistence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionInventoryAndCollectiblesPersistenceTest::RunTest(const FString& Parameters)
{
	UPlayerSessionStateSubsystem* Subsystem = SessionTestHelpers::CreateTestSubsystem();

	UItemDefinition* WoodDef = SessionTestHelpers::CreateTestItemDef(TEXT("Wood"), TEXT("Wood Stick"), 10);
	UItemDefinition* MedkitDef = SessionTestHelpers::CreateTestItemDef(TEXT("Medkit"), TEXT("Medkit"), 1);
	UItemDefinition* StarterDef = SessionTestHelpers::CreateTestItemDef(TEXT("Starter"), TEXT("Starter Junk"), 5);

	UCollectibleDefinition* Note1 = SessionTestHelpers::CreateTestCollectibleDef(TEXT("Note1"), TEXT("Forest Note"));
	UCollectibleDefinition* Note2 = SessionTestHelpers::CreateTestCollectibleDef(TEXT("Note2"), TEXT("Beach Note"));
	UCollectibleDefinition* StarterNote = SessionTestHelpers::CreateTestCollectibleDef(TEXT("StarterNote"), TEXT("Starter Note"));

	// Simulate Level A player collecting items and notes.
	UInventoryComponent* InvA = nullptr;
	UCollectiblesComponent* CollA = nullptr;
	AActor* PlayerA = SessionTestHelpers::CreateDummyPlayerActor(InvA, CollA);

	InvA->TryAddItem(FInventoryItem(WoodDef, 7));
	InvA->TryAddItem(FInventoryItem(MedkitDef, 1));
	InvA->SetSlotLocked(0, true);

	CollA->TryCollect(Note1);
	CollA->TryCollect(Note2);

	Subsystem->SaveStateFromActor(PlayerA);

	TestTrue(TEXT("Pending restore flag set after save"), Subsystem->HasPendingPlayerRestore());
	TestTrue(TEXT("HasSavedSnapshot is true"), Subsystem->HasSavedSnapshot());

	// Simulate Level B player spawning with its own default/initial items and notes.
	UInventoryComponent* InvB = nullptr;
	UCollectiblesComponent* CollB = nullptr;
	AActor* PlayerB = SessionTestHelpers::CreateDummyPlayerActor(InvB, CollB);

	InvB->TryAddItem(FInventoryItem(StarterDef, 3));
	CollB->TryCollect(StarterNote);

	// Restore saved state onto Level B player.
	const bool bRestored = Subsystem->RestoreStateToActor(PlayerB, true);
	TestTrue(TEXT("RestoreStateToActor succeeds"), bRestored);
	TestFalse(TEXT("Pending restore flag consumed after restore"), Subsystem->HasPendingPlayerRestore());

	// Verify Level B inventory matches Level A exactly (no leftover StarterDef).
	TestEqual(TEXT("Wood quantity restored"), InvB->GetTotalQuantityOfItem(WoodDef), 7);
	TestEqual(TEXT("Medkit quantity restored"), InvB->GetTotalQuantityOfItem(MedkitDef), 1);
	TestEqual(TEXT("Starter item wiped on restore"), InvB->GetTotalQuantityOfItem(StarterDef), 0);
	TestTrue(TEXT("Slot 0 lock flag preserved"), InvB->GetSlot(0).bIsLocked);
	TestFalse(TEXT("Slot 1 lock flag preserved"), InvB->GetSlot(1).bIsLocked);

	// Verify Level B collectibles match Level A in exact order (no leftover StarterNote).
	TestEqual(TEXT("Collected count restored"), CollB->GetCollectedCount(), 2);
	TestTrue(TEXT("Index 0 is Note1"), CollB->GetCollectibleAt(0) == Note1);
	TestTrue(TEXT("Index 1 is Note2"), CollB->GetCollectibleAt(1) == Note2);
	TestFalse(TEXT("StarterNote wiped on restore"), CollB->HasCollected(StarterNote));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSessionCompletedTrailsAndResetTest,
	"Empty.Session.CompletedTrailsAndReset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionCompletedTrailsAndResetTest::RunTest(const FString& Parameters)
{
	UPlayerSessionStateSubsystem* Subsystem = SessionTestHelpers::CreateTestSubsystem();

	TestFalse(TEXT("Trail not completed initially"), Subsystem->IsTrailCompleted(TEXT("PortalTrail")));

	Subsystem->MarkTrailCompleted(TEXT("PortalTrail"));
	Subsystem->MarkTrailCompleted(TEXT("NoteTrail"));
	Subsystem->MarkTrailCompleted(NAME_None);

	TestTrue(TEXT("PortalTrail marked completed"), Subsystem->IsTrailCompleted(TEXT("PortalTrail")));
	TestTrue(TEXT("NoteTrail marked completed"), Subsystem->IsTrailCompleted(TEXT("NoteTrail")));
	TestEqual(TEXT("Exactly 2 valid completed trails stored"), Subsystem->GetCompletedTrailIds().Num(), 2);

	TSet<FName> RestoredSet;
	Subsystem->SyncCompletedTrailsToSet(RestoredSet);
	TestTrue(TEXT("Synced set contains PortalTrail"), RestoredSet.Contains(TEXT("PortalTrail")));
	TestTrue(TEXT("Synced set contains NoteTrail"), RestoredSet.Contains(TEXT("NoteTrail")));

	// Resetting session state (e.g., New Game or end of session) clears everything.
	Subsystem->ClearSessionState();
	TestFalse(TEXT("PortalTrail cleared after ClearSessionState"), Subsystem->IsTrailCompleted(TEXT("PortalTrail")));
	TestFalse(TEXT("HasSavedSnapshot false after ClearSessionState"), Subsystem->HasSavedSnapshot());
	TestFalse(TEXT("HasPendingPlayerRestore false after ClearSessionState"), Subsystem->HasPendingPlayerRestore());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLevelPortalInteractionContractTest,
	"Empty.Session.LevelPortalInterface",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLevelPortalInteractionContractTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("Transient game world created"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	FEditorScriptExecutionGuard ScriptGuard;

	ALevelPortalActor* Portal = TestWorld->SpawnActor<ALevelPortalActor>();
	AActor* Interactor = TestWorld->SpawnActor<AActor>();
	TestNotNull(TEXT("Portal spawned in test world"), Portal);
	TestNotNull(TEXT("Interactor spawned in test world"), Interactor);

	if (Portal && Interactor)
	{
		TestTrue(TEXT("Portal implements IInteractableInterface"), Portal->Implements<UInteractableInterface>());
		TestFalse(TEXT("Cannot interact before TargetLevel is configured"), IInteractableInterface::Execute_CanInteract(Portal, Interactor));
		TestTrue(TEXT("Prompt is empty when portal cannot be interacted with"), IInteractableInterface::Execute_GetInteractionPrompt(Portal, Interactor).IsEmpty());

		const TSoftObjectPtr<UWorld> BeachLevel(FSoftObjectPath(TEXT("/Game/VolcanicBeach/L_VolcanicBeach.L_VolcanicBeach")));
		Portal->SetTargetLevel(BeachLevel);
		Portal->SetInteractionPrompt(FText::FromString(TEXT("Travel to Volcanic Beach")));

		TestTrue(TEXT("Can interact once TargetLevel is set"), IInteractableInterface::Execute_CanInteract(Portal, Interactor));
		TestFalse(TEXT("Cannot interact with null interactor"), IInteractableInterface::Execute_CanInteract(Portal, nullptr));
		TestEqual(
			TEXT("Prompt returns configured text"),
			IInteractableInterface::Execute_GetInteractionPrompt(Portal, Interactor).ToString(),
			FString(TEXT("Travel to Volcanic Beach")));

		Portal->SetPortalEnabled(false);
		TestFalse(TEXT("Cannot interact when portal disabled"), IInteractableInterface::Execute_CanInteract(Portal, Interactor));
		TestTrue(TEXT("Prompt is empty when portal disabled"), IInteractableInterface::Execute_GetInteractionPrompt(Portal, Interactor).IsEmpty());
	}

	TestWorld->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSessionSpawnOverrideTest,
	"Empty.Session.SpawnLocationOverride",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSessionSpawnOverrideTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("Transient game world created"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	UPlayerSessionStateSubsystem* Subsystem = SessionTestHelpers::CreateTestSubsystem();

	// 1. Custom location + rotation override without moving any PlayerStart.
	AActor* PlayerActor = TestWorld->SpawnActor<AActor>();
	TestNotNull(TEXT("PlayerActor spawned"), PlayerActor);
	if (PlayerActor)
	{
		USceneComponent* Root = NewObject<USceneComponent>(PlayerActor);
		PlayerActor->SetRootComponent(Root);
		Root->RegisterComponent();
		PlayerActor->SetActorLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);

		FLevelTravelSpawnOverride CustomOverride;
		CustomOverride.bUseCustomLocation = true;
		CustomOverride.CustomLocation = FVector(1250.0, -3400.0, 220.0);
		CustomOverride.bOverrideRotation = true;
		CustomOverride.CustomRotation = FRotator(0.0, 90.0, 0.0);

		Subsystem->SetPendingSpawnOverride(CustomOverride);
		TestTrue(TEXT("HasPendingSpawnOverride true for custom location"), Subsystem->HasPendingSpawnOverride());

		const bool bApplied = Subsystem->ApplyPendingSpawnOverrideToActor(PlayerActor, true);
		TestTrue(TEXT("ApplyPendingSpawnOverrideToActor succeeds"), bApplied);
		TestFalse(TEXT("Pending override consumed after apply"), Subsystem->HasPendingSpawnOverride());
		TestTrue(TEXT("Actor moved to exact custom location"), PlayerActor->GetActorLocation().Equals(CustomOverride.CustomLocation, 1.0));
		TestTrue(TEXT("Actor rotated to custom rotation"), PlayerActor->GetActorRotation().Equals(CustomOverride.CustomRotation, 1.0));
	}

	// 2. Tagged PlayerStart resolution without touching the default PlayerStart.
	APlayerStart* DefaultStart = TestWorld->SpawnActor<APlayerStart>(FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator);
	APlayerStart* WellStart = TestWorld->SpawnActor<APlayerStart>(FVector(5000.0, 2000.0, 300.0), FRotator(0.0, 180.0, 0.0));
	if (DefaultStart && WellStart)
	{
		WellStart->PlayerStartTag = TEXT("FromForestWell");

		FLevelTravelSpawnOverride TagOverride;
		TagOverride.PlayerStartTag = TEXT("FromForestWell");
		Subsystem->SetPendingSpawnOverride(TagOverride);

		AActor* ResolvedStart = Subsystem->FindPendingTaggedPlayerStart(TestWorld, true);
		TestTrue(TEXT("Resolved tagged PlayerStart matches WellStart"), ResolvedStart == WellStart);
		TestFalse(TEXT("Tagged override consumed after resolution"), Subsystem->HasPendingSpawnOverride());
	}

	TestWorld->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
