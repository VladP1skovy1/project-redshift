#include "ShiftingWorld/ShiftingWorldManager.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/InteractionComponent.h"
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

void AShiftingWorldManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindInteractionComponent();
	Super::EndPlay(EndPlayReason);
}

void AShiftingWorldManager::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!BiomeConfig)
	{
		return;
	}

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

	EnsureInteractionBinding(PlayerPawn);

	const FIntPoint PlayerChunk = FShiftingTerrainSampler::WorldToChunkCoord(PlayerLocation, static_cast<double>(ChunkSize));

	if (WorldDirector)
	{
		WorldDirector->UpdateDirector(DeltaTime, PlayerLocation, CameraForward2D, PlayerChunk);

		// When the player turns around significantly and no trail is active, roll a chance for a trail to appear behind them.
		if (WorldDirector->ConsumePendingTurnAroundRoll() && !WorldDirector->HasActiveTrail())
		{
			TryRollBehindPlayerTrail(PlayerChunk, PlayerLocation, CameraForward2D);
		}
	}

	if (PlayerChunk != CurrentPlayerChunk)
	{
		CurrentPlayerChunk = PlayerChunk;
		ReconcileActiveGrid(PlayerChunk, PlayerLocation, CameraForward2D);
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

	if (InMinShiftDistance > KINDA_SMALL_NUMBER)
	{
		const double ClosestX = FMath::Clamp(PlayerLocation.X, MinX, MaxX);
		const double ClosestY = FMath::Clamp(PlayerLocation.Y, MinY, MaxY);
		const double DistSqToChunk = FMath::Square(PlayerLocation.X - ClosestX) + FMath::Square(PlayerLocation.Y - ClosestY);
		if (DistSqToChunk < FMath::Square(static_cast<double>(InMinShiftDistance)))
		{
			return false;
		}
	}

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

void AShiftingWorldManager::EnsureInteractionBinding(APawn* PlayerPawn)
{
	UInteractionComponent* InteractionComp = PlayerPawn ? PlayerPawn->FindComponentByClass<UInteractionComponent>() : nullptr;
	if (BoundInteractionComponent.Get() == InteractionComp)
	{
		return;
	}

	UnbindInteractionComponent();

	if (InteractionComp)
	{
		BoundInteractionComponent = InteractionComp;
		InteractionComp->OnInteractedWithActor.AddDynamic(this, &AShiftingWorldManager::HandlePlayerInteractedWithActor);
	}
}

void AShiftingWorldManager::UnbindInteractionComponent()
{
	if (BoundInteractionComponent.IsValid())
	{
		BoundInteractionComponent->OnInteractedWithActor.RemoveDynamic(this, &AShiftingWorldManager::HandlePlayerInteractedWithActor);
	}
	BoundInteractionComponent.Reset();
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

	EnsureInteractionBinding(PlayerPawn);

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
				? WorldDirector->RequestChunkDescriptor(Coord, CurrentPlayerChunk, CameraForward2D, static_cast<double>(ChunkSize), BiomeConfig->TerrainNoise)
				: FChunkDescriptor();

			Chunk->RebuildChunk(Descriptor, BiomeConfig, static_cast<double>(ChunkSize), MeshGridResolution, Now);
			if (WorldDirector && Chunk->GetSpawnedFinalActor())
			{
				WorldDirector->RegisterSpawnedFinalActor(Chunk->GetSpawnedFinalActor());
			}
			ActiveChunks.Add(Coord, Chunk);
		}
	}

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

void AShiftingWorldManager::ReconcileActiveGrid(
	const FIntPoint& PlayerChunk,
	const FVector& PlayerLocation,
	const FVector& CameraForward2D)
{
	UWorld* World = GetWorld();
	const float Now = World ? World->GetTimeSeconds() : 0.0f;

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
			TArray<FIntPoint> DissolvedCoords;
			if (WorldDirector && WorldDirector->NotifyChunkUnloaded(OldChunk->GetDescriptor(), Now, DissolvedCoords))
			{
				ClearTrailVisualsOnCoords(DissolvedCoords);
			}

			OldChunk->DeactivateToPool();
			FreeChunkPool.Add(OldChunk);
		}
	}

	// 2. Optionally roll a new trail ahead in the newly streaming forward fog if none is active.
	if (WorldDirector && !WorldDirector->HasActiveTrail())
	{
		WorldDirector->TrySpawnTrailAheadOfPlayer(
			PlayerLocation,
			CameraForward2D,
			ActiveGridRadius,
			static_cast<double>(ChunkSize),
			Now);
	}

	// 3. Drop queued coordinates no longer inside the active square.
	PendingBuildQueue.RemoveAll([this, &PlayerChunk](const FPendingChunkBuild& Entry)
	{
		const bool bOutOfRange = FMath::Max(
			FMath::Abs(Entry.Coord.X - PlayerChunk.X),
			FMath::Abs(Entry.Coord.Y - PlayerChunk.Y)) > ActiveGridRadius;
		if (bOutOfRange)
		{
			PendingBuildSet.Remove(Entry.Coord);
		}
		return bOutOfRange;
	});

	// 4. Enqueue missing coordinates inside the active square.
	for (int32 DY = -ActiveGridRadius; DY <= ActiveGridRadius; ++DY)
	{
		for (int32 DX = -ActiveGridRadius; DX <= ActiveGridRadius; ++DX)
		{
			const FIntPoint Coord(PlayerChunk.X + DX, PlayerChunk.Y + DY);
			if (!ActiveChunks.Contains(Coord) && !PendingBuildSet.Contains(Coord))
			{
				EnqueueChunkBuild(Coord, false);
			}
		}
	}

	// 5. Prioritize forward & closer chunks so forward movement never outruns generation.
	const FVector PlayerChunkCenter = FShiftingTerrainSampler::ChunkCoordToWorldCenter(PlayerChunk, static_cast<double>(ChunkSize));
	PendingBuildQueue.Sort([this, &PlayerChunkCenter, &CameraForward2D](const FPendingChunkBuild& A, const FPendingChunkBuild& B)
	{
		const FVector CenterA = FShiftingTerrainSampler::ChunkCoordToWorldCenter(A.Coord, static_cast<double>(ChunkSize));
		const FVector CenterB = FShiftingTerrainSampler::ChunkCoordToWorldCenter(B.Coord, static_cast<double>(ChunkSize));

		const FVector OffsetA = CenterA - PlayerChunkCenter;
		const FVector OffsetB = CenterB - PlayerChunkCenter;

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
		EnqueueChunkBuild(BestCoord, true);
	}
}

void AShiftingWorldManager::TryRollBehindPlayerTrail(
	const FIntPoint& PlayerChunk,
	const FVector& PlayerLocation,
	const FVector& CameraForward2D)
{
	UWorld* World = GetWorld();
	if (!World || !WorldDirector)
	{
		return;
	}

	TArray<FIntPoint> NewTrailCoords;
	if (!WorldDirector->TrySpawnTrailBehindPlayer(
		PlayerLocation,
		CameraForward2D,
		PlayerChunk,
		static_cast<double>(ChunkSize),
		World->GetTimeSeconds(),
		NewTrailCoords))
	{
		return;
	}

	// Queue any already-loaded chunks behind the player's back to receive the new trail waypoints immediately.
	for (const FIntPoint& TrailCoord : NewTrailCoords)
	{
		if (TrailCoord != PlayerChunk && ActiveChunks.Contains(TrailCoord))
		{
			if (IsChunkSafelyBehindPlayer(TrailCoord, static_cast<double>(ChunkSize), PlayerLocation, CameraForward2D, 0.0f, MaxBehindDot))
			{
				EnqueueChunkBuild(TrailCoord, false);
			}
		}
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
		const FPendingChunkBuild Entry = PendingBuildQueue[0];
		PendingBuildQueue.RemoveAt(0);
		PendingBuildSet.Remove(Entry.Coord);

		const int32 DistChebyshev = FMath::Max(
			FMath::Abs(Entry.Coord.X - PlayerChunk.X),
			FMath::Abs(Entry.Coord.Y - PlayerChunk.Y));
		if (DistChebyshev > ActiveGridRadius)
		{
			continue;
		}

		AShiftingChunkActor* TargetChunk = nullptr;
		if (TObjectPtr<AShiftingChunkActor>* ExistingPtr = ActiveChunks.Find(Entry.Coord))
		{
			TargetChunk = ExistingPtr->Get();

			// If this is a behind-the-back reset of an UNVISITED trail chunk, dissolve the entire active trail!
			if (Entry.bIsBehindPlayerShift && WorldDirector)
			{
				TArray<FIntPoint> DissolvedCoords;
				if (WorldDirector->NotifyChunkShiftingBehindPlayer(Entry.Coord, Now, DissolvedCoords))
				{
					ClearTrailVisualsOnCoords(DissolvedCoords);
				}
			}
		}
		else if (!FreeChunkPool.IsEmpty())
		{
			TargetChunk = FreeChunkPool.Pop(EAllowShrinking::No);
			ActiveChunks.Add(Entry.Coord, TargetChunk);
		}

		if (!TargetChunk)
		{
			continue;
		}

		const FChunkDescriptor NewDescriptor = WorldDirector
			? WorldDirector->RequestChunkDescriptor(Entry.Coord, PlayerChunk, CameraForward2D, static_cast<double>(ChunkSize), BiomeConfig->TerrainNoise)
			: FChunkDescriptor();

		TargetChunk->RebuildChunk(NewDescriptor, BiomeConfig, static_cast<double>(ChunkSize), MeshGridResolution, Now);

		if (WorldDirector && TargetChunk->GetSpawnedFinalActor())
		{
			WorldDirector->RegisterSpawnedFinalActor(TargetChunk->GetSpawnedFinalActor());
		}

		++RebuiltThisFrame;
	}
}

void AShiftingWorldManager::ClearTrailVisualsOnCoords(const TArray<FIntPoint>& Coords)
{
	for (const FIntPoint& Coord : Coords)
	{
		if (TObjectPtr<AShiftingChunkActor>* ChunkPtr = ActiveChunks.Find(Coord))
		{
			if (AShiftingChunkActor* Chunk = ChunkPtr->Get())
			{
				Chunk->ClearTrailContent(true);
			}
		}
	}
}

void AShiftingWorldManager::EnqueueChunkBuild(const FIntPoint& Coord, bool bIsBehindShift)
{
	if (PendingBuildSet.Contains(Coord))
	{
		// If a newly spawned trail claims a chunk that was previously queued as a behind-the-back shift,
		// clear the shift flag so building the new trail chunk doesn't immediately dissolve itself!
		if (!bIsBehindShift)
		{
			for (FPendingChunkBuild& Existing : PendingBuildQueue)
			{
				if (Existing.Coord == Coord)
				{
					Existing.bIsBehindPlayerShift = false;
					break;
				}
			}
		}
		return;
	}

	PendingBuildQueue.Add({ Coord, bIsBehindShift });
	PendingBuildSet.Add(Coord);
}

void AShiftingWorldManager::HandlePlayerInteractedWithActor(AActor* Interactor, AActor* TargetActor)
{
	UWorld* World = GetWorld();
	if (WorldDirector && World)
	{
		WorldDirector->HandlePlayerInteractedWithActor(TargetActor, World->GetTimeSeconds());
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
		else if (Chunk->GetDescriptor().Role == EChunkRole::PointOfInterest)
		{
			Color = FColor::Yellow;
		}
		else if (Chunk->GetDescriptor().Role == EChunkRole::Trail)
		{
			Color = FColor::Orange;
		}
		else if (PendingBuildSet.Contains(Pair.Key))
		{
			Color = FColor::Red;
		}
		else if (Chunk->GetRebuildCount() > 1)
		{
			Color = FColor::Magenta;
		}

		DrawDebugBox(World, Center, FVector(HalfSize - 50.0, HalfSize - 50.0, 20.0), Color, false, -1.0f, 0, 12.0f);
	}

	// Draw active trail spine curve & goal beacon when a trail is active.
	if (WorldDirector && WorldDirector->HasActiveTrail())
	{
		const FGeneratedTrailLayout& Layout = WorldDirector->GetActiveTrailLayout();
		for (int32 i = 1; i < Layout.SpinePoints2D.Num(); ++i)
		{
			const FVector2D& P0 = Layout.SpinePoints2D[i - 1];
			const FVector2D& P1 = Layout.SpinePoints2D[i];
			const FVector W0(P0.X, P0.Y, FShiftingTerrainSampler::SampleBaseHeight(P0.X, P0.Y, BiomeConfig->TerrainNoise) + 150.0);
			const FVector W1(P1.X, P1.Y, FShiftingTerrainSampler::SampleBaseHeight(P1.X, P1.Y, BiomeConfig->TerrainNoise) + 150.0);
			DrawDebugLine(World, W0, W1, FColor::Orange, false, -1.0f, 0, 16.0f);
		}

		const FVector GoalBase(
			Layout.FinalObjectWorldPos2D.X,
			Layout.FinalObjectWorldPos2D.Y,
			FShiftingTerrainSampler::SampleBaseHeight(Layout.FinalObjectWorldPos2D.X, Layout.FinalObjectWorldPos2D.Y, BiomeConfig->TerrainNoise));
		DrawDebugLine(World, GoalBase, GoalBase + FVector(0.0, 0.0, 1800.0), FColor::Yellow, false, -1.0f, 0, 20.0f);
	}
}
