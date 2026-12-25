#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ShiftingWorld/Data/ShiftingWorldTypes.h"
#include "ShiftingWorld/Director/ShiftingWorldDirector.h"
#include "ShiftingWorld/Generation/ShiftingTerrainSampler.h"
#include "ShiftingWorld/ShiftingWorldManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FShiftingTerrainSeamContinuityTest,
	"Empty.ShiftingWorld.TerrainSeamContinuity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FShiftingTerrainSeamContinuityTest::RunTest(const FString& Parameters)
{
	constexpr double ChunkSize = 3000.0;
	FShiftingNoiseConfig Noise;
	Noise.BaseFrequency = 0.0002f;
	Noise.Amplitude = 300.0f;
	Noise.Octaves = 3;

	FChunkDescriptor WildernessChunk;
	WildernessChunk.GridCoord = FIntPoint(0, 0);
	WildernessChunk.bFlattenInterior = false;

	FChunkDescriptor PoIChunk;
	PoIChunk.GridCoord = FIntPoint(1, 0);
	PoIChunk.bFlattenInterior = true;
	PoIChunk.FlattenTargetZ = 150.0f;
	PoIChunk.FlattenBlendMargin = 600.0f;

	// Shared border at WorldX = 3000.0, Y in [0, 3000].
	for (int32 Sample = 0; Sample <= 10; ++Sample)
	{
		const double Y = (static_cast<double>(Sample) / 10.0) * ChunkSize;
		const float HLeft = FShiftingTerrainSampler::SampleChunkHeight(ChunkSize, Y, WildernessChunk, ChunkSize, Noise);
		const float HRight = FShiftingTerrainSampler::SampleChunkHeight(ChunkSize, Y, PoIChunk, ChunkSize, Noise);

		TestEqual(TEXT("Shared border height matches exactly even next to flattened PoI"), HLeft, HRight, 0.001f);
	}

	// Center of PoIChunk should reach FlattenTargetZ cleanly.
	const FVector PoICenter = FShiftingTerrainSampler::ChunkCoordToWorldCenter(PoIChunk.GridCoord, ChunkSize);
	const float CenterH = FShiftingTerrainSampler::SampleChunkHeight(PoICenter.X, PoICenter.Y, PoIChunk, ChunkSize, Noise);
	TestEqual(TEXT("PoI interior center reaches target flatten height"), CenterH, 150.0f, 0.01f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FShiftingCoordinateMathTest,
	"Empty.ShiftingWorld.CoordinateMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FShiftingCoordinateMathTest::RunTest(const FString& Parameters)
{
	constexpr double ChunkSize = 3000.0;

	TestEqual(TEXT("Origin maps to (0,0)"), FShiftingTerrainSampler::WorldToChunkCoord(FVector(0.0, 0.0, 0.0), ChunkSize).X, 0);
	TestEqual(TEXT("Positive inside chunk 0"), FShiftingTerrainSampler::WorldToChunkCoord(FVector(2999.0, 1500.0, 0.0), ChunkSize).X, 0);
	TestEqual(TEXT("Just past positive edge -> chunk 1"), FShiftingTerrainSampler::WorldToChunkCoord(FVector(3001.0, 0.0, 0.0), ChunkSize).X, 1);
	TestEqual(TEXT("Negative -1 -> chunk -1"), FShiftingTerrainSampler::WorldToChunkCoord(FVector(-1.0, -1.0, 0.0), ChunkSize).X, -1);
	TestEqual(TEXT("Negative -1 Y -> chunk -1"), FShiftingTerrainSampler::WorldToChunkCoord(FVector(-1.0, -1.0, 0.0), ChunkSize).Y, -1);
	TestEqual(TEXT("Negative -3001 -> chunk -2"), FShiftingTerrainSampler::WorldToChunkCoord(FVector(-3001.0, 0.0, 0.0), ChunkSize).X, -2);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FShiftingBehindPlayerSafetyTest,
	"Empty.ShiftingWorld.BehindPlayerSafety",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FShiftingBehindPlayerSafetyTest::RunTest(const FString& Parameters)
{
	constexpr double ChunkSize = 3000.0;
	constexpr float MinShiftDist = 3400.0f;
	constexpr float MaxBehindDot = -0.25f;

	// Player stands at center of chunk (0, 0) looking along +X.
	const FVector PlayerPos(1500.0, 1500.0, 0.0);
	const FVector FacingPosX(1.0, 0.0, 0.0);

	// Own chunk (0,0) must NEVER shift.
	TestFalse(TEXT("Player's own chunk cannot shift"),
		AShiftingWorldManager::IsChunkSafelyBehindPlayer(FIntPoint(0, 0), ChunkSize, PlayerPos, FacingPosX, MinShiftDist, MaxBehindDot));

	// Chunk ahead (2,0) must NEVER shift.
	TestFalse(TEXT("Chunk ahead cannot shift"),
		AShiftingWorldManager::IsChunkSafelyBehindPlayer(FIntPoint(2, 0), ChunkSize, PlayerPos, FacingPosX, MinShiftDist, MaxBehindDot));

	// Immediately behind (-1,0) has nearest edge at X=0 -> distance 1500 < 3400 -> must NOT shift yet!
	TestFalse(TEXT("Chunk directly behind but within fog range cannot shift"),
		AShiftingWorldManager::IsChunkSafelyBehindPlayer(FIntPoint(-1, 0), ChunkSize, PlayerPos, FacingPosX, MinShiftDist, MaxBehindDot));

	// Two chunks behind (-2,0) has nearest edge at X=-3000 -> distance 4500 >= 3400 and all 4 corners strictly behind -> SAFE to shift!
	TestTrue(TEXT("Chunk 2 behind past fog wall IS safe to shift"),
		AShiftingWorldManager::IsChunkSafelyBehindPlayer(FIntPoint(-2, 0), ChunkSize, PlayerPos, FacingPosX, MinShiftDist, MaxBehindDot));

	// Turning 180 degrees to face -X makes (-2,0) ahead -> no longer safe!
	TestFalse(TEXT("Chunk (-2,0) stops being shiftable when player turns toward it"),
		AShiftingWorldManager::IsChunkSafelyBehindPlayer(FIntPoint(-2, 0), ChunkSize, PlayerPos, FVector(-1.0, 0.0, 0.0), MinShiftDist, MaxBehindDot));

	// Director allocates distinct seeds on repeated requests for the same coordinate.
	FShiftingNoiseConfig Noise;
	UShiftingWorldDirector* Director = NewObject<UShiftingWorldDirector>(GetTransientPackage());
	Director->InitializeSeed(42);
	const FChunkDescriptor First = Director->RequestChunkDescriptor(FIntPoint(-2, 0), FIntPoint(0, 0), FacingPosX, ChunkSize, Noise);
	const FChunkDescriptor Second = Director->RequestChunkDescriptor(FIntPoint(-2, 0), FIntPoint(0, 0), FacingPosX, ChunkSize, Noise);
	TestTrue(TEXT("Repeated chunk requests produce distinct seeds for shifting"), First.Seed != Second.Seed);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
