#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Collectibles/Data/CollectibleDefinition.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "ShiftingWorld/Data/ShiftingTrailDefinition.h"
#include "ShiftingWorld/Director/ShiftingWorldDirector.h"
#include "ShiftingWorld/Generation/ShiftingTrailPathGenerator.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FShiftingTrailPathGenerationTest,
	"Empty.ShiftingWorld.TrailPathGeneration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FShiftingTrailPathGenerationTest::RunTest(const FString& Parameters)
{
	UStaticMesh* DummyMeshA = NewObject<UStaticMesh>(GetTransientPackage());
	UStaticMesh* DummyMeshB = NewObject<UStaticMesh>(GetTransientPackage());
	UStaticMesh* DummyMeshC = NewObject<UStaticMesh>(GetTransientPackage());

	UShiftingTrailDefinition* TrailDef = NewObject<UShiftingTrailDefinition>(GetTransientPackage());
	TrailDef->TrailId = TEXT("TestTrail");
	TrailDef->TrailLengthRange = FVector2D(6000.0, 9000.0);
	TrailDef->WaypointSpacingRange = FVector2D(500.0, 750.0);
	TrailDef->MaxTurnAnglePerStep = 35.0f;
	TrailDef->MaxHeadingDeviation = 65.0f;

	for (UStaticMesh* Mesh : { DummyMeshA, DummyMeshB, DummyMeshC })
	{
		FShiftingTrailWaypointMesh Entry;
		Entry.Mesh = Mesh;
		TrailDef->WaypointMeshes.Add(Entry);
	}

	const FVector2D StartPos(1000.0, 1000.0);
	const FVector2D BaseDir(1.0, 0.0);
	constexpr double ChunkSize = 3000.0;

	const FGeneratedTrailLayout Layout = FShiftingTrailPathGenerator::GenerateTrailLayout(
		TrailDef, StartPos, BaseDir, ChunkSize, 12345);

	TestTrue(TEXT("Generated trail layout is valid"), Layout.bIsValid);
	TestTrue(TEXT("Has multiple spine points"), Layout.SpinePoints2D.Num() >= 8);
	TestTrue(TEXT("Ordered chunk coords non-empty"), Layout.OrderedChunkCoords.Num() >= 2);
	TestTrue(TEXT("Last chunk coord matches FinalObjectChunkCoord"),
		Layout.OrderedChunkCoords.Last() == Layout.FinalObjectChunkCoord);

	// Verify strictly non-backtracking along BaseDir and spacing bounds.
	double TotalArcLength = 0.0;
	for (int32 i = 1; i < Layout.SpinePoints2D.Num(); ++i)
	{
		const FVector2D Segment = Layout.SpinePoints2D[i] - Layout.SpinePoints2D[i - 1];
		const double SegLen = Segment.Size();
		TotalArcLength += SegLen;

		const double ForwardProjection = FVector2D::DotProduct(Segment.GetSafeNormal(), BaseDir);
		TestTrue(TEXT("Every trail step progresses forward without turning back"), ForwardProjection > 0.1);

		// All interior waypoint steps respect spacing bounds (final segment may be shorter to hit TargetLength).
		if (i < Layout.SpinePoints2D.Num() - 1)
		{
			TestTrue(TEXT("Interior spacing >= min"), SegLen >= 499.0);
			TestTrue(TEXT("Interior spacing <= max"), SegLen <= 751.0);
		}
	}

	TestTrue(TEXT("Total arc length >= MinLength"), TotalArcLength >= 5999.0);
	TestTrue(TEXT("Total arc length <= MaxLength"), TotalArcLength <= 9001.0);

	// Verify all mesh indices stay within valid 0..2 range.
	for (const TPair<FIntPoint, TArray<FChunkTrailWaypoint>>& Pair : Layout.WaypointsByChunk)
	{
		for (const FChunkTrailWaypoint& WP : Pair.Value)
		{
			TestTrue(TEXT("Waypoint mesh index valid"), WP.MeshIndex >= 0 && WP.MeshIndex < 3);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FShiftingTrailLifecycleTest,
	"Empty.ShiftingWorld.TrailLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FShiftingTrailLifecycleTest::RunTest(const FString& Parameters)
{
	UStaticMesh* DummyMesh = NewObject<UStaticMesh>(GetTransientPackage());
	UCollectibleDefinition* DummyCollectible = NewObject<UCollectibleDefinition>(GetTransientPackage());
	DummyCollectible->CollectibleId = TEXT("TrailNote1");

	UShiftingTrailDefinition* TrailDef = NewObject<UShiftingTrailDefinition>(GetTransientPackage());
	TrailDef->TrailId = TEXT("OnlyTrail");
	TrailDef->TrailLengthRange = FVector2D(7500.0, 9000.0);
	TrailDef->WaypointSpacingRange = FVector2D(600.0, 800.0);
	TrailDef->FinalObjectType = ETrailFinalObjectType::Collectible;
	TrailDef->FinalCollectibleDefinition = DummyCollectible;

	FShiftingTrailWaypointMesh MeshEntry;
	MeshEntry.Mesh = DummyMesh;
	TrailDef->WaypointMeshes.Add(MeshEntry);

	UShiftingWorldDirector* Director = NewObject<UShiftingWorldDirector>(GetTransientPackage());
	Director->InitializeSeed(777);
	Director->SetAvailableTrails({ TrailDef });

	const FVector PlayerPos(1500.0, 1500.0, 0.0);
	const FVector FacingPosX(1.0, 0.0, 0.0);
	const FIntPoint PlayerChunk(0, 0);
	constexpr double ChunkSize = 3000.0;

	// 1. Force spawn behind player -> succeeds and guarantees exclusivity (second spawn rejected while active).
	TArray<FIntPoint> TrailCoords;
	TestTrue(TEXT("Behind-player trail spawns"),
		Director->TrySpawnTrailBehindPlayer(PlayerPos, FacingPosX, PlayerChunk, ChunkSize, 10.0f, TrailCoords, true));
	TestTrue(TEXT("Director now has an active trail"), Director->HasActiveTrail());
	TestTrue(TEXT("Trail spans at least 2 chunks"), TrailCoords.Num() >= 2);

	TArray<FIntPoint> DuplicateCoords;
	TestFalse(TEXT("Second trail cannot spawn while one is active"),
		Director->TrySpawnTrailBehindPlayer(PlayerPos, FacingPosX, PlayerChunk, ChunkSize, 11.0f, DuplicateCoords, true));

	// 2. Build trail chunks so they are loaded with waypoints, then advance player into chunk [0] and [1].
	FShiftingNoiseConfig DummyNoise;
	for (const FIntPoint& Coord : TrailCoords)
	{
		Director->RequestChunkDescriptor(Coord, PlayerChunk, FacingPosX, ChunkSize, DummyNoise);
	}

	Director->UpdateDirector(0.1f, PlayerPos, FacingPosX, TrailCoords[0]);
	Director->UpdateDirector(0.1f, PlayerPos, FacingPosX, TrailCoords[1]);
	TestEqual(TEXT("FurthestVisitedChunkIndex advanced to 1"), Director->GetFurthestVisitedTrailChunkIndex(), 1);

	TArray<FIntPoint> DissolvedCoords;
	TestFalse(TEXT("Shifting already-passed chunk [0] does NOT dissolve trail"),
		Director->NotifyChunkShiftingBehindPlayer(TrailCoords[0], 12.0f, DissolvedCoords));
	TestTrue(TEXT("Trail still active after passed chunk shifts"), Director->HasActiveTrail());

	// 3. Shifting an UNVISITED chunk (FinalObjectChunkCoord, index > 1) MUST dissolve the whole trail!
	const FIntPoint UnvisitedCoord = TrailCoords.Last();
	if (TrailCoords.Num() >= 3)
	{
		TestTrue(TEXT("Shifting unvisited trail chunk dissolves entire trail"),
			Director->NotifyChunkShiftingBehindPlayer(UnvisitedCoord, 13.0f, DissolvedCoords));
		TestFalse(TEXT("Trail is now inactive after dissolution"), Director->HasActiveTrail());
		TestEqual(TEXT("Dissolved coords list returned all trail chunks"), DissolvedCoords.Num(), TrailCoords.Num());
	}
	else
	{
		Director->DissolveActiveTrail(13.0f, DissolvedCoords);
		TestFalse(TEXT("Trail dissolved cleanly"), Director->HasActiveTrail());
	}

	// 4. Respawn the uncompleted trail, then complete it via Final Object interaction -> must NEVER spawn again!
	TestTrue(TEXT("Uncompleted trail can respawn after dissolution"),
		Director->TrySpawnTrailBehindPlayer(PlayerPos, FacingPosX, PlayerChunk, ChunkSize, 30.0f, TrailCoords, true));

	AActor* FakeFinalActor = NewObject<AActor>(GetTransientPackage());
	Director->RegisterSpawnedFinalActor(FakeFinalActor);

	// Simulate Destroy() called inside Interact() marking the actor as garbage/pending-kill before OnInteractedWithActor fires.
	FakeFinalActor->MarkAsGarbage();

	TestTrue(TEXT("Interacting with Final Actor completes the trail even when destroyed during Interact"),
		Director->HandlePlayerInteractedWithActor(FakeFinalActor, 35.0f));
	TestFalse(TEXT("Trail cleared after completion"), Director->HasActiveTrail());
	TestTrue(TEXT("Trail marked permanently completed"), Director->IsTrailCompleted(TEXT("OnlyTrail")));

	TestFalse(TEXT("Completed trail NEVER spawns again"),
		Director->TrySpawnTrailBehindPlayer(PlayerPos, FacingPosX, PlayerChunk, ChunkSize, 60.0f, TrailCoords, true));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
