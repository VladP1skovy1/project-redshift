#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Collectibles/Components/CollectiblesComponent.h"
#include "Collectibles/Data/CollectibleDefinition.h"

namespace CollectiblesTestHelpers
{
	UCollectibleDefinition* CreateTestCollectible(const FName Id, const FString& Name, const FString& Content, const FString& Metadata)
	{
		UCollectibleDefinition* Def = NewObject<UCollectibleDefinition>(GetTransientPackage());
		Def->CollectibleId = Id;
		Def->DisplayName = FText::FromString(Name);
		Def->ContentText = FText::FromString(Content);
		Def->MetadataText = FText::FromString(Metadata);
		return Def;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FCollectiblesAddAndDeduplicateTest,
	"Empty.Collectibles.AddAndDeduplicate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCollectiblesAddAndDeduplicateTest::RunTest(const FString& Parameters)
{
	UCollectibleDefinition* NoteA = CollectiblesTestHelpers::CreateTestCollectible(
		TEXT("NoteA"), TEXT("Ship Log #1"), TEXT("Line 1\nLine 2"), TEXT("Author: Captain"));
	UCollectibleDefinition* NoteB = CollectiblesTestHelpers::CreateTestCollectible(
		TEXT("NoteB"), TEXT("Island Map Notes"), TEXT("North shore\nVolcano peak"), TEXT("Date: Day 4"));

	UCollectiblesComponent* Comp = NewObject<UCollectiblesComponent>(GetTransientPackage());

	TestFalse(TEXT("Null collectible is rejected"), Comp->TryCollect(nullptr));
	TestEqual(TEXT("Initially empty"), Comp->GetCollectedCount(), 0);

	TestTrue(TEXT("Collect NoteA succeeds"), Comp->TryCollect(NoteA));
	TestTrue(TEXT("HasCollected NoteA"), Comp->HasCollected(NoteA));
	TestTrue(TEXT("HasCollectedById NoteA"), Comp->HasCollectedById(TEXT("NoteA")));
	TestFalse(TEXT("Duplicate NoteA rejected"), Comp->TryCollect(NoteA));
	TestEqual(TEXT("Count stays 1 after duplicate"), Comp->GetCollectedCount(), 1);

	TestTrue(TEXT("Collect NoteB succeeds"), Comp->TryCollect(NoteB));
	TestEqual(TEXT("Count is 2"), Comp->GetCollectedCount(), 2);
	TestTrue(TEXT("Index 0 is NoteA"), Comp->GetCollectibleAt(0) == NoteA);
	TestTrue(TEXT("Index 1 is NoteB"), Comp->GetCollectibleAt(1) == NoteB);
	TestTrue(TEXT("Out of bounds returns null"), Comp->GetCollectibleAt(5) == nullptr);

	Comp->ClearAll();
	TestEqual(TEXT("Count is 0 after ClearAll"), Comp->GetCollectedCount(), 0);
	TestFalse(TEXT("NoteA no longer collected after ClearAll"), Comp->HasCollected(NoteA));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
