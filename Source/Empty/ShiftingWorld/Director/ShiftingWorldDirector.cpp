#include "ShiftingWorld/Director/ShiftingWorldDirector.h"

UShiftingWorldDirector::UShiftingWorldDirector()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UShiftingWorldDirector::BeginPlay()
{
	Super::BeginPlay();

	const int32 StartSeed = bUseRandomInitialSeed ? FMath::Rand() : FixedInitialSeed;
	InitializeSeed(StartSeed);
}

void UShiftingWorldDirector::InitializeSeed(int32 Seed)
{
	GenerationCounter = Seed;
}

FChunkDescriptor UShiftingWorldDirector::RequestChunkDescriptor(
	const FIntPoint& GridCoord,
	const FIntPoint& PlayerChunk,
	const FVector& CameraForward2D)
{
	FChunkDescriptor Descriptor;
	Descriptor.GridCoord = GridCoord;
	Descriptor.Seed = AllocateNextSeed();
	Descriptor.Role = EChunkRole::Wilderness;
	Descriptor.bIsPinned = false;
	return Descriptor;
}

bool UShiftingWorldDirector::CanShiftChunk(const FChunkDescriptor& Descriptor) const
{
	return !Descriptor.bIsPinned;
}

void UShiftingWorldDirector::NotifyChunkUnloaded(const FChunkDescriptor& Descriptor)
{
	// Reserved for future trail/PoI lifecycle cleanup when a chunk leaves the active ring.
}

void UShiftingWorldDirector::UpdateDirector(float DeltaTime, const FVector& PlayerLocation, const FVector& CameraForward)
{
	// Reserved for future exclusive weighted trail scheduling and gaze-lock sight checks.
}

int32 UShiftingWorldDirector::AllocateNextSeed()
{
	// Weyl-style stride ensures consecutive seeds produce uncorrelated FRandomStream sequences.
	GenerationCounter += 7919;
	return (GenerationCounter == 0) ? 7919 : GenerationCounter;
}
