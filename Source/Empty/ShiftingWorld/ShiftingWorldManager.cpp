#include "ShiftingWorld/ShiftingWorldManager.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "ShiftingWorld/Actors/ShiftingChunkActor.h"
#include "ShiftingWorld/Data/ShiftingBiomeConfig.h"
#include "ShiftingWorld/Director/ShiftingWorldDirector.h"
#include "ShiftingWorld/Generation/ShiftingTerrainSampler.h"
#include "Empty.h"

AShiftingWorldManager::AShiftingWorldManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	WorldDirector = CreateDefaultSubobject<UShiftingWorldDirector>(TEXT("WorldDirector"));
	ChunkActorClass = AShiftingChunkActor::StaticClass();
}

void AShiftingWorldManager::BeginPlay()
{
	Super::BeginPlay();

	if (!BiomeConfig)
	{
		UE_LOG(LogEmpty, Warning, TEXT("AShiftingWorldManager '%s' has no BiomeConfig assigned. Procedural terrain will not generate."), *GetName());
		return;
	}

	InitializeChunkPoolAndInitialGrid();
}

void AShiftingWorldManager::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!BiomeConfig)
	{
		return;
	}

	// Retry initialization if the player pawn wasn't spawned yet during BeginPlay.
	if (!bIsInitialized)
	{
		InitializeChunkPoolAndInitialGrid();
		if (!bIsInitialized)
		{
			return;
		}
	}

	FVector PlayerLocation;
	FVector CameraForward2D;
	APawn* PlayerPawn = nullptr;
	if (!GetPlayerViewState(PlayerLocation, CameraForward2D, PlayerPawn))
	{
		return;
	}

	if (WorldDirector)
	{
		WorldDirector->UpdateDirector(DeltaTime, PlayerLocation, CameraForward2D);
	}

	const FIntPoint PlayerChunk = FShiftingTerrainSampler::WorldToChunkCoord(PlayerLocation, static_cast<double>(ChunkSize));
	if (PlayerChunk != CurrentPlayerChunk)
	{
		CurrentPlayerChunk = PlayerChunk;
		ReconcileActiveGrid(PlayerChunk, CameraForward2D);
	}

	if (bEnableBehindPlayerShifting)
	{
		TimeSinceLastShiftScan += DeltaTime;
		if (TimeSinceLastShiftScan >= ShiftCheckInterval)
		{
			TimeSinceLastShiftScan = 0.0f;
			TryQueueBehindPlayerShift(PlayerChunk, PlayerLocation, CameraForward2D);
		}
	}

	ProcessPendingRebuilds(PlayerChunk, CameraForward2D);

	if (bDrawDebugGrid)
	{
		DrawDebugChunks(PlayerChunk);
	}
}

bool AShiftingWorldManager::IsChunkSafelyBehindPlayer(
	const FIntPoint& ChunkCoord,
	double InChunkSize,
	const FVector& PlayerLocation,
	const FVector& CameraForward2D,
	float InMinShiftDistance,
	float InMaxBehindDot)
{
	const FVector Forward2D = FVector(CameraForward2D.X, CameraForward2D.Y, 0.0).GetSafeNormal();
	if (Forward2D.IsNearlyZero())
	{
		return false;
	}

	const double MinX = static_cast<double>(ChunkCoord.X) * InChunkSize;
	const double MinY = static_cast<double>(ChunkCoord.Y) * InChunkSize;
	const double MaxX = MinX + InChunkSize;
	const double MaxY = MinY + InChunkSize;

	// 1. Ensure the CLOSEST point on the chunk's 2D bounds is beyond the fog opacity threshold.
	const double ClosestX = FMath::Clamp(PlayerLocation.X, MinX, MaxX);
	const double ClosestY = FMath::Clamp(PlayerLocation.Y, MinY, MaxY);
	const double DistSqToChunk = FMath::Square(PlayerLocation.X - ClosestX) + FMath::Square(PlayerLocation.Y - ClosestY);
	if (DistSqToChunk < FMath::Square(static_cast<double>(InMinShiftDistance)))
	{
		return false;
	}

	// 2. Ensure ALL 4 corners of the chunk lie strictly behind the player's camera cone.
	const FVector2D Corners[4] = {
		FVector2D(MinX, MinY),
		FVector2D(MaxX, MinY),
		FVector2D(MinX, MaxY),
		FVector2D(MaxX, MaxY)
	};

	for (const FVector2D& Corner : Corners)
	{
		const FVector ToCorner(Corner.X - PlayerLocation.X, Corner.Y - PlayerLocation.Y, 0.0);
		const FVector DirToCorner = ToCorner.GetSafeNormal();
		if (FVector::DotProduct(Forward2D, DirToCorner) >= static_cast<double>(InMaxBehindDot))
		{
			return false;
		}
	}

	return true;
}

bool AShiftingWorldManager::GetPlayerViewState(FVector& OutLocation, FVector& OutCameraForward2D, APawn*& OutPawn) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC)
	{
		return false;
	}

	OutPawn = PC->GetPawn();
	if (!OutPawn)
	{
		return false;
	}

	FVector ViewLoc;
	FRotator ViewRot;
	PC->GetPlayerViewPoint(ViewLoc, ViewRot);

	OutLocation = OutPawn->GetActorLocation();
	const FVector Forward = ViewRot.Vector();
	OutCameraForward2D = FVector(Forward.X, Forward.Y, 0.0).GetSafeNormal();
	if (OutCameraForward2D.IsNearlyZero())
	{
		const FVector ActorFwd = OutPawn->GetActorForwardVector();
		OutCameraForward2D = FVector(ActorFwd.X, ActorFwd.Y, 0.0).GetSafeNormal();
	}

	return true;
}

void AShiftingWorldManager::InitializeChunkPoolAndInitialGrid()
{
	UWorld* World = GetWorld();
	if (!World || !BiomeConfig)
	{
		return;
	}

	FVector PlayerLocation;
	FVector CameraForward2D;
	APawn* PlayerPawn = nullptr;
	if (!GetPlayerViewState(PlayerLocation, CameraForward2D, PlayerPawn))
	{
		return;
	}

	const int32 GridSide = (ActiveGridRadius * 2) + 1;
	const int32 PoolSize = GridSide * GridSide;
	UClass* SpawnClass = ChunkActorClass ? ChunkActorClass.Get() : AShiftingChunkActor::StaticClass();

	FreeChunkPool.Reserve(PoolSize);
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (int32 i = 0; i < PoolSize; ++i)
	{
		if (AShiftingChunkActor* Chunk = World->SpawnActor<AShiftingChunkActor>(SpawnClass, FTransform::Identity, SpawnParams))
		{
			Chunk->ConfigureForBiome(BiomeConfig);
			Chunk->DeactivateToPool();
			FreeChunkPool.Add(Chunk);
		}
	}

	CurrentPlayerChunk = FShiftingTerrainSampler::WorldToChunkCoord(PlayerLocation, static_cast<double>(ChunkSize));
	const float Now = World->GetTimeSeconds();

	// Synchronously populate the initial grid on frame 0 so the player immediately stands on solid terrain.
	for (int32 DY = -ActiveGridRadius; DY <= ActiveGridRadius; ++DY)
	{
		for (int32 DX = -ActiveGridRadius; DX <= ActiveGridRadius; ++DX)
		{
			if (FreeChunkPool.IsEmpty())
			{
				break;
			}

			const FIntPoint Coord(CurrentPlayerChunk.X + DX, CurrentPlayerChunk.Y + DY);
			AShiftingChunkActor* Chunk = FreeChunkPool.Pop(EAllowShrinking::No);
			const FChunkDescriptor Descriptor = WorldDirector
				? WorldDirector->RequestChunkDescriptor(Coord, CurrentPlayerChunk, CameraForward2D)
				: FChunkDescriptor();

			Chunk->RebuildChunk(Descriptor, BiomeConfig, static_cast<double>(ChunkSize), MeshGridResolution, Now);
			ActiveChunks.Add(Coord, Chunk);
		}
	}

	// Safely lift/snap the starting player pawn onto the generated rolling terrain.
	if (bSnapPlayerToTerrainOnStart && PlayerPawn)
	{
		if (const TObjectPtr<AShiftingChunkActor>* StartChunkPtr = ActiveChunks.Find(CurrentPlayerChunk))
		{
			const float GroundZ = FShiftingTerrainSampler::SampleChunkHeight(
				PlayerLocation.X,
				PlayerLocation.Y,
				(*StartChunkPtr)->GetDescriptor(),
				static_cast<double>(ChunkSize),
				BiomeConfig->TerrainNoise);

			float HalfHeight = 96.0f;
			if (const ACharacter* PlayerChar = Cast<ACharacter>(PlayerPawn))
			{
				if (const UCapsuleComponent* Capsule = PlayerChar->GetCapsuleComponent())
				{
					HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
				}
			}

			const FVector SafeLocation(PlayerLocation.X, PlayerLocation.Y, static_cast<double>(GroundZ + HalfHeight + 10.0f));
			PlayerPawn->SetActorLocation(SafeLocation, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	bIsInitialized = true;
}

void AShiftingWorldManager::ReconcileActiveGrid(const FIntPoint& PlayerChunk, const FVector& CameraForward2D)
{
	// 1. Free chunks that scrolled outside the active square.
	TArray<FIntPoint> CoordsToRemove;
	for (const TPair<FIntPoint, TObjectPtr<AShiftingChunkActor>>& Pair : ActiveChunks)
	{
		const int32 DistChebyshev = FMath::Max(
			FMath::Abs(Pair.Key.X - PlayerChunk.X),
			FMath::Abs(Pair.Key.Y - PlayerChunk.Y));

		if (DistChebyshev > ActiveGridRadius)
		{
			CoordsToRemove.Add(Pair.Key);
		}
	}

	for (const FIntPoint& OldCoord : CoordsToRemove)
	{
		if (TObjectPtr<AShiftingChunkActor> OldChunk = ActiveChunks.FindAndRemoveChecked(OldCoord))
		{
			if (WorldDirector)
			{
				WorldDirector->NotifyChunkUnloaded(OldChunk->GetDescriptor());
			}
			OldChunk->DeactivateToPool();
			FreeChunkPool.Add(OldChunk);
		}
	}

	// 2. Drop any queued coordinates that are no longer inside the active square.
	PendingBuildQueue.RemoveAll([this, &PlayerChunk](const FIntPoint& QueuedCoord)
	{
		const bool bOutOfRange = FMath::Max(
			FMath::Abs(QueuedCoord.X - PlayerChunk.X),
			FMath::Abs(QueuedCoord.Y - PlayerChunk.Y)) > ActiveGridRadius;
		if (bOutOfRange)
		{
			PendingBuildSet.Remove(QueuedCoord);
		}
		return bOutOfRange;
	});

	// 3. Enqueue missing coordinates inside the active square.
	for (int32 DY = -ActiveGridRadius; DY <= ActiveGridRadius; ++DY)
	{
		for (int32 DX = -ActiveGridRadius; DX <= ActiveGridRadius; ++DX)
		{
			const FIntPoint Coord(PlayerChunk.X + DX, PlayerChunk.Y + DY);
			if (!ActiveChunks.Contains(Coord) && !PendingBuildSet.Contains(Coord))
			{
				PendingBuildQueue.Add(Coord);
				PendingBuildSet.Add(Coord);
			}
		}
	}

	// 4. Prioritize chunks closest and ahead of the player so forward movement never outruns generation.
	const FVector PlayerChunkCenter = FShiftingTerrainSampler::ChunkCoordToWorldCenter(PlayerChunk, static_cast<double>(ChunkSize));
	PendingBuildQueue.Sort([this, &PlayerChunkCenter, &CameraForward2D](const FIntPoint& A, const FIntPoint& B)
	{
		const FVector CenterA = FShiftingTerrainSampler::ChunkCoordToWorldCenter(A, static_cast<double>(ChunkSize));
		const FVector CenterB = FShiftingTerrainSampler::ChunkCoordToWorldCenter(B, static_cast<double>(ChunkSize));

		const FVector OffsetA = CenterA - PlayerChunkCenter;
		const FVector OffsetB = CenterB - PlayerChunkCenter;

		// Lower score = higher priority (closer + more in front of camera).
		const double ScoreA = OffsetA.Size2D() - (FVector::DotProduct(OffsetA.GetSafeNormal2D(), CameraForward2D) * static_cast<double>(ChunkSize));
		const double ScoreB = OffsetB.Size2D() - (FVector::DotProduct(OffsetB.GetSafeNormal2D(), CameraForward2D) * static_cast<double>(ChunkSize));
		return ScoreA < ScoreB;
	});
}

void AShiftingWorldManager::TryQueueBehindPlayerShift(
	const FIntPoint& PlayerChunk,
	const FVector& PlayerLocation,
	const FVector& CameraForward2D)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float Now = World->GetTimeSeconds();
	FIntPoint BestCoord = FIntPoint::ZeroValue;
	float OldestRebuildTime = FLT_MAX;
	bool bFoundCandidate = false;

	for (const TPair<FIntPoint, TObjectPtr<AShiftingChunkActor>>& Pair : ActiveChunks)
	{
		const FIntPoint& Coord = Pair.Key;
		const AShiftingChunkActor* Chunk = Pair.Value.Get();

		if (!Chunk || Coord == PlayerChunk || PendingBuildSet.Contains(Coord))
		{
			continue;
		}

		if (WorldDirector && !WorldDirector->CanShiftChunk(Chunk->GetDescriptor()))
		{
			continue;
		}

		if ((Now - Chunk->GetLastRebuildTime()) < ChunkShiftCooldown)
		{
			continue;
		}

		if (!IsChunkSafelyBehindPlayer(Coord, static_cast<double>(ChunkSize), PlayerLocation, CameraForward2D, MinShiftDistance, MaxBehindDot))
		{
			continue;
		}

		if (Chunk->GetLastRebuildTime() < OldestRebuildTime)
		{
			OldestRebuildTime = Chunk->GetLastRebuildTime();
			BestCoord = Coord;
			bFoundCandidate = true;
		}
	}

	if (bFoundCandidate)
	{
		PendingBuildQueue.Add(BestCoord);
		PendingBuildSet.Add(BestCoord);
	}
}

void AShiftingWorldManager::ProcessPendingRebuilds(const FIntPoint& PlayerChunk, const FVector& CameraForward2D)
{
	UWorld* World = GetWorld();
	if (!World || PendingBuildQueue.IsEmpty())
	{
		return;
	}

	const float Now = World->GetTimeSeconds();
	int32 RebuiltThisFrame = 0;

	while (!PendingBuildQueue.IsEmpty() && RebuiltThisFrame < MaxChunksRebuiltPerFrame)
	{
		const FIntPoint TargetCoord = PendingBuildQueue[0];
		PendingBuildQueue.RemoveAt(0);
		PendingBuildSet.Remove(TargetCoord);

		// Ignore if the player already moved past this coordinate.
		const int32 DistChebyshev = FMath::Max(
			FMath::Abs(TargetCoord.X - PlayerChunk.X),
			FMath::Abs(TargetCoord.Y - PlayerChunk.Y));
		if (DistChebyshev > ActiveGridRadius)
		{
			continue;
		}

		AShiftingChunkActor* TargetChunk = nullptr;
		if (TObjectPtr<AShiftingChunkActor>* ExistingPtr = ActiveChunks.Find(TargetCoord))
		{
			// Behind-the-back shift of an existing active chunk.
			TargetChunk = ExistingPtr->Get();
		}
		else if (!FreeChunkPool.IsEmpty())
		{
			// Newly entered coordinate claiming a pooled chunk.
			TargetChunk = FreeChunkPool.Pop(EAllowShrinking::No);
			ActiveChunks.Add(TargetCoord, TargetChunk);
		}

		if (!TargetChunk)
		{
			continue;
		}

		const FChunkDescriptor NewDescriptor = WorldDirector
			? WorldDirector->RequestChunkDescriptor(TargetCoord, PlayerChunk, CameraForward2D)
			: FChunkDescriptor();

		TargetChunk->RebuildChunk(NewDescriptor, BiomeConfig, static_cast<double>(ChunkSize), MeshGridResolution, Now);
		++RebuiltThisFrame;
	}
}

void AShiftingWorldManager::DrawDebugChunks(const FIntPoint& PlayerChunk) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const double HalfSize = static_cast<double>(ChunkSize) * 0.5;
	for (const TPair<FIntPoint, TObjectPtr<AShiftingChunkActor>>& Pair : ActiveChunks)
	{
		const AShiftingChunkActor* Chunk = Pair.Value.Get();
		if (!Chunk)
		{
			continue;
		}

		FVector Center = FShiftingTerrainSampler::ChunkCoordToWorldCenter(Pair.Key, static_cast<double>(ChunkSize));
		Center.Z = FShiftingTerrainSampler::SampleBaseHeight(Center.X, Center.Y, BiomeConfig->TerrainNoise) + 120.0;

		FColor Color = FColor::Green;
		if (Pair.Key == PlayerChunk)
		{
			Color = FColor::Cyan;
		}
		else if (PendingBuildSet.Contains(Pair.Key))
		{
			Color = FColor::Red;
		}
		else if (Chunk->GetDescriptor().bIsPinned)
		{
			Color = FColor::Yellow;
		}
		else if (Chunk->GetRebuildCount() > 1)
		{
			Color = FColor::Magenta;
		}

		DrawDebugBox(World, Center, FVector(HalfSize - 50.0, HalfSize - 50.0, 20.0), Color, false, -1.0f, 0, 12.0f);
	}
}
