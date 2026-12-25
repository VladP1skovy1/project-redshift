#include "ShiftingWorld/Actors/ShiftingChunkActor.h"
#include "Collectibles/World/WorldCollectibleActor.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Inventory/World/WorldItemActor.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "ShiftingWorld/Data/ShiftingBiomeConfig.h"
#include "ShiftingWorld/Data/ShiftingTrailDefinition.h"
#include "ShiftingWorld/Generation/ShiftingTerrainSampler.h"

AShiftingChunkActor::AShiftingChunkActor()
{
	PrimaryActorTick.bCanEverTick = false;

	GroundMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("GroundMesh"));
	SetRootComponent(GroundMesh);

	GroundMesh->SetMobility(EComponentMobility::Movable);
	GroundMesh->bUseAsyncCooking = false;
	GroundMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GroundMesh->SetCollisionObjectType(ECC_WorldStatic);
	GroundMesh->SetCollisionResponseToAllChannels(ECR_Block);
	GroundMesh->SetCastShadow(false);
}

void AShiftingChunkActor::ConfigureForBiome(const UShiftingBiomeConfig* InBiome)
{
	if (!InBiome)
	{
		return;
	}

	if (InBiome->GroundMaterial)
	{
		GroundMesh->SetMaterial(0, InBiome->GroundMaterial);
	}

	const int32 DesiredLayers = InBiome->PropLayers.Num();

	while (PropHISMComponents.Num() < DesiredLayers)
	{
		const int32 LayerIdx = PropHISMComponents.Num();
		const FName CompName(*FString::Printf(TEXT("PropLayerHISM_%d"), LayerIdx));
		UHierarchicalInstancedStaticMeshComponent* HISM = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, CompName);
		HISM->SetMobility(EComponentMobility::Movable);
		HISM->SetupAttachment(GroundMesh);
		HISM->RegisterComponent();
		PropHISMComponents.Add(HISM);
	}

	for (int32 LayerIdx = 0; LayerIdx < PropHISMComponents.Num(); ++LayerIdx)
	{
		UHierarchicalInstancedStaticMeshComponent* HISM = PropHISMComponents[LayerIdx];
		if (!HISM)
		{
			continue;
		}

		if (LayerIdx < DesiredLayers)
		{
			const FShiftingPropLayer& Layer = InBiome->PropLayers[LayerIdx];
			HISM->SetStaticMesh(Layer.Mesh);
			HISM->SetCastShadow(Layer.bCastShadows);
			HISM->SetCullDistances(Layer.StartCullDistance, Layer.EndCullDistance);
			HISM->SetGenerateOverlapEvents(false);

			if (Layer.bEnableCollision)
			{
				HISM->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				HISM->SetCollisionObjectType(ECC_WorldStatic);
				HISM->SetCollisionResponseToAllChannels(ECR_Block);
			}
			else
			{
				HISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}

			HISM->SetVisibility(true);
		}
		else
		{
			HISM->ClearInstances();
			HISM->SetVisibility(false);
		}
	}
}

void AShiftingChunkActor::RebuildChunk(
	const FChunkDescriptor& InDescriptor,
	const UShiftingBiomeConfig* InBiome,
	double ChunkSize,
	int32 GridResolution,
	float CurrentWorldTime)
{
	if (!InBiome || ChunkSize <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	ClearTrailContent(true);

	CurrentDescriptor = InDescriptor;
	LastRebuildTime = CurrentWorldTime;
	++RebuildCount;

	const FVector ChunkOrigin = FShiftingTerrainSampler::ChunkCoordToWorldOrigin(InDescriptor.GridCoord, ChunkSize);
	SetActorLocation(ChunkOrigin, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorHiddenInGame(false);

	ConfigureForBiome(InBiome);
	BuildTerrainMesh(InDescriptor, InBiome, ChunkSize, GridResolution);
	PopulatePropLayers(InDescriptor, InBiome, ChunkSize);
	PopulateTrailContent(InDescriptor, InBiome, ChunkSize);
}

void AShiftingChunkActor::ClearTrailContent(bool bDestroyFinalActor)
{
	for (UInstancedStaticMeshComponent* ISM : WaypointISMComponents)
	{
		if (ISM)
		{
			ISM->ClearInstances();
			ISM->SetVisibility(false);
		}
	}

	if (bDestroyFinalActor && SpawnedFinalActor.IsValid())
	{
		SpawnedFinalActor->Destroy();
	}
	SpawnedFinalActor.Reset();

	CurrentDescriptor.TrailPayload = FChunkTrailPayload();
	CurrentDescriptor.Role = EChunkRole::Wilderness;
	CurrentDescriptor.TrailThemeId = NAME_None;
}

void AShiftingChunkActor::DeactivateToPool()
{
	ClearTrailContent(true);

	for (UHierarchicalInstancedStaticMeshComponent* HISM : PropHISMComponents)
	{
		if (HISM)
		{
			HISM->ClearInstances();
		}
	}

	SetActorHiddenInGame(true);
}

void AShiftingChunkActor::EnsureTriangleCache(int32 GridResolution)
{
	const int32 SafeRes = FMath::Clamp(GridResolution, 2, 128);
	if (CachedGridResolution == SafeRes && !CachedTriangles.IsEmpty())
	{
		return;
	}

	CachedGridResolution = SafeRes;
	const int32 VertsPerSide = SafeRes + 1;
	CachedTriangles.Reset(SafeRes * SafeRes * 6);

	for (int32 Row = 0; Row < SafeRes; ++Row)
	{
		for (int32 Col = 0; Col < SafeRes; ++Col)
		{
			const int32 Idx = Col + (Row * VertsPerSide);

			CachedTriangles.Add(Idx);
			CachedTriangles.Add(Idx + VertsPerSide);
			CachedTriangles.Add(Idx + 1);

			CachedTriangles.Add(Idx + 1);
			CachedTriangles.Add(Idx + VertsPerSide);
			CachedTriangles.Add(Idx + VertsPerSide + 1);
		}
	}
}

void AShiftingChunkActor::EnsureWaypointISMCount(int32 DesiredCount)
{
	const int32 ClampedDesired = FMath::Clamp(DesiredCount, 0, UShiftingTrailDefinition::MaxWaypointMeshes);
	while (WaypointISMComponents.Num() < ClampedDesired)
	{
		const int32 Idx = WaypointISMComponents.Num();
		const FName CompName(*FString::Printf(TEXT("TrailWaypointISM_%d"), Idx));
		UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this, CompName);
		ISM->SetMobility(EComponentMobility::Movable);
		ISM->SetupAttachment(GroundMesh);
		ISM->SetGenerateOverlapEvents(false);
		ISM->RegisterComponent();
		WaypointISMComponents.Add(ISM);
	}
}

void AShiftingChunkActor::BuildTerrainMesh(
	const FChunkDescriptor& InDescriptor,
	const UShiftingBiomeConfig* InBiome,
	double ChunkSize,
	int32 GridResolution)
{
	const int32 SafeRes = FMath::Clamp(GridResolution, 2, 128);
	EnsureTriangleCache(SafeRes);

	const int32 VertsPerSide = SafeRes + 1;
	const int32 TotalVerts = VertsPerSide * VertsPerSide;
	const double Step = ChunkSize / static_cast<double>(SafeRes);
	const double SafeUVTile = FMath::Max(10.0, static_cast<double>(InBiome->UVTileSize));
	const FVector ChunkOrigin = FShiftingTerrainSampler::ChunkCoordToWorldOrigin(InDescriptor.GridCoord, ChunkSize);

	TArray<FVector> Vertices;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> VertexColors;
	TArray<FProcMeshTangent> Tangents;

	Vertices.SetNumUninitialized(TotalVerts);
	Normals.SetNumUninitialized(TotalVerts);
	UVs.SetNumUninitialized(TotalVerts);
	VertexColors.SetNumUninitialized(TotalVerts);
	Tangents.SetNumUninitialized(TotalVerts);

	int32 VertIdx = 0;
	for (int32 Row = 0; Row < VertsPerSide; ++Row)
	{
		const double LocalY = static_cast<double>(Row) * Step;
		const double WorldY = ChunkOrigin.Y + LocalY;

		for (int32 Col = 0; Col < VertsPerSide; ++Col)
		{
			const double LocalX = static_cast<double>(Col) * Step;
			const double WorldX = ChunkOrigin.X + LocalX;

			const float Z = FShiftingTerrainSampler::SampleChunkHeight(
				WorldX, WorldY, InDescriptor, ChunkSize, InBiome->TerrainNoise);
			const FVector Normal = FShiftingTerrainSampler::SampleChunkNormal(
				WorldX, WorldY, InDescriptor, ChunkSize, InBiome->TerrainNoise);

			Vertices[VertIdx] = FVector(LocalX, LocalY, static_cast<double>(Z));
			Normals[VertIdx] = Normal;
			UVs[VertIdx] = FVector2D(WorldX / SafeUVTile, WorldY / SafeUVTile);
			VertexColors[VertIdx] = FLinearColor::White;

			const FVector TangentDir = (FVector::ForwardVector - (FVector::DotProduct(FVector::ForwardVector, Normal) * Normal)).GetSafeNormal();
			Tangents[VertIdx] = FProcMeshTangent(TangentDir, false);

			++VertIdx;
		}
	}

	GroundMesh->CreateMeshSection_LinearColor(0, Vertices, CachedTriangles, Normals, UVs, VertexColors, Tangents, true);
}

void AShiftingChunkActor::PopulatePropLayers(
	const FChunkDescriptor& InDescriptor,
	const UShiftingBiomeConfig* InBiome,
	double ChunkSize)
{
	const FVector ChunkOrigin = FShiftingTerrainSampler::ChunkCoordToWorldOrigin(InDescriptor.GridCoord, ChunkSize);
	FRandomStream Stream(InDescriptor.Seed);

	const int32 LayerCount = FMath::Min(InBiome->PropLayers.Num(), PropHISMComponents.Num());
	for (int32 LayerIdx = 0; LayerIdx < LayerCount; ++LayerIdx)
	{
		UHierarchicalInstancedStaticMeshComponent* HISM = PropHISMComponents[LayerIdx];
		if (!HISM)
		{
			continue;
		}

		HISM->ClearInstances();

		const FShiftingPropLayer& Layer = InBiome->PropLayers[LayerIdx];
		if (!Layer.Mesh)
		{
			continue;
		}

		const int32 SafeMin = FMath::Max(0, Layer.MinCountPerChunk);
		const int32 SafeMax = FMath::Max(SafeMin, Layer.MaxCountPerChunk);
		const int32 TargetCount = Stream.RandRange(SafeMin, SafeMax);
		if (TargetCount <= 0)
		{
			continue;
		}

		const double Padding = FMath::Clamp(static_cast<double>(Layer.EdgePadding), 0.0, ChunkSize * 0.45);
		const double MinLocal = Padding;
		const double MaxLocal = ChunkSize - Padding;
		const float MinNormalZ = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(Layer.MaxSlopeDegrees, 0.0f, 89.0f)));
		const double MinSpacingSq = FMath::Square(static_cast<double>(FMath::Max(0.0f, Layer.MinSpacing)));
		const bool bCheckSpacing = MinSpacingSq > KINDA_SMALL_NUMBER;

		const double MinScale = FMath::Max(0.05, FMath::Min(Layer.ScaleRange.X, Layer.ScaleRange.Y));
		const double MaxScale = FMath::Max(MinScale, FMath::Max(Layer.ScaleRange.X, Layer.ScaleRange.Y));

		TArray<FTransform> InstanceTransforms;
		InstanceTransforms.Reserve(TargetCount);

		TArray<FVector2D> PlacedPositions;
		if (bCheckSpacing)
		{
			PlacedPositions.Reserve(TargetCount);
		}

		const int32 MaxAttempts = TargetCount * 3;
		for (int32 Attempt = 0; Attempt < MaxAttempts && InstanceTransforms.Num() < TargetCount; ++Attempt)
		{
			const double LocalX = Stream.FRandRange(MinLocal, MaxLocal);
			const double LocalY = Stream.FRandRange(MinLocal, MaxLocal);
			const FVector2D CandidatePos(LocalX, LocalY);

			// Prevent colliding props (trees/rocks) from overlapping trail waypoints, or clear everything inside an optional Final Object clearing.
			bool bInExclusionZone = false;
			for (const FChunkExclusionZone& Zone : InDescriptor.ExclusionZones)
			{
				if (Zone.bClearNonCollidingProps || Layer.bEnableCollision)
				{
					const double RadiusSq = FMath::Square(static_cast<double>(Zone.Radius));
					if (FVector2D::DistSquared(CandidatePos, Zone.LocalPosition) < RadiusSq)
					{
						bInExclusionZone = true;
						break;
					}
				}
			}
			if (bInExclusionZone)
			{
				continue;
			}

			if (bCheckSpacing)
			{
				bool bTooClose = false;
				for (const FVector2D& ExistingPos : PlacedPositions)
				{
					if (FVector2D::DistSquared(CandidatePos, ExistingPos) < MinSpacingSq)
					{
						bTooClose = true;
						break;
					}
				}
				if (bTooClose)
				{
					continue;
				}
			}

			const double WorldX = ChunkOrigin.X + LocalX;
			const double WorldY = ChunkOrigin.Y + LocalY;

			const FVector Normal = FShiftingTerrainSampler::SampleChunkNormal(
				WorldX, WorldY, InDescriptor, ChunkSize, InBiome->TerrainNoise);

			if (Normal.Z < MinNormalZ)
			{
				continue;
			}

			const float Z = FShiftingTerrainSampler::SampleChunkHeight(
				WorldX, WorldY, InDescriptor, ChunkSize, InBiome->TerrainNoise);

			FQuat InstanceRot = FQuat::Identity;
			if (Layer.bAlignToTerrainNormal)
			{
				InstanceRot = FQuat::FindBetweenNormals(FVector::UpVector, Normal);
			}
			if (Layer.bRandomYaw)
			{
				const float RandomYaw = Stream.FRandRange(0.0f, 360.0f);
				InstanceRot = InstanceRot * FQuat(FVector::UpVector, FMath::DegreesToRadians(RandomYaw));
			}

			const double Scale = Stream.FRandRange(MinScale, MaxScale);
			const FVector LocalPos(LocalX, LocalY, static_cast<double>(Z + Layer.ZOffset));
			InstanceTransforms.Emplace(InstanceRot, LocalPos, FVector(Scale));

			if (bCheckSpacing)
			{
				PlacedPositions.Emplace(LocalX, LocalY);
			}
		}

		if (!InstanceTransforms.IsEmpty())
		{
			HISM->AddInstances(InstanceTransforms, false, false);
		}
	}
}

void AShiftingChunkActor::PopulateTrailContent(
	const FChunkDescriptor& InDescriptor,
	const UShiftingBiomeConfig* InBiome,
	double ChunkSize)
{
	if (!InDescriptor.TrailPayload.HasTrailContent())
	{
		return;
	}

	const UShiftingTrailDefinition* TrailDef = InDescriptor.TrailPayload.TrailDefinition;
	const int32 UsableMeshCount = TrailDef->GetUsableWaypointMeshCount();
	const FVector ChunkOrigin = FShiftingTerrainSampler::ChunkCoordToWorldOrigin(InDescriptor.GridCoord, ChunkSize);

	if (!InDescriptor.TrailPayload.Waypoints.IsEmpty() && UsableMeshCount > 0)
	{
		EnsureWaypointISMCount(UsableMeshCount);

		TArray<TArray<FTransform>> TransformsByMesh;
		TransformsByMesh.SetNum(UsableMeshCount);

		for (const FChunkTrailWaypoint& Waypoint : InDescriptor.TrailPayload.Waypoints)
		{
			if (!TrailDef->WaypointMeshes.IsValidIndex(Waypoint.MeshIndex) || Waypoint.MeshIndex >= UsableMeshCount)
			{
				continue;
			}

			const FShiftingTrailWaypointMesh& MeshCfg = TrailDef->WaypointMeshes[Waypoint.MeshIndex];
			if (!MeshCfg.Mesh)
			{
				continue;
			}

			const double WorldX = Waypoint.WorldPosition2D.X;
			const double WorldY = Waypoint.WorldPosition2D.Y;
			const float Z = FShiftingTerrainSampler::SampleChunkHeight(
				WorldX, WorldY, InDescriptor, ChunkSize, InBiome->TerrainNoise);

			FQuat MarkerRot = FQuat::Identity;
			if (MeshCfg.bAlignToTerrainNormal)
			{
				const FVector Normal = FShiftingTerrainSampler::SampleChunkNormal(
					WorldX, WorldY, InDescriptor, ChunkSize, InBiome->TerrainNoise);
				MarkerRot = FQuat::FindBetweenNormals(FVector::UpVector, Normal);
			}

			MarkerRot = MarkerRot * FQuat(FVector::UpVector, FMath::DegreesToRadians(Waypoint.YawDegrees));

			const FVector LocalPos(WorldX - ChunkOrigin.X, WorldY - ChunkOrigin.Y, static_cast<double>(Z + MeshCfg.ZOffset));
			TransformsByMesh[Waypoint.MeshIndex].Emplace(MarkerRot, LocalPos, FVector(static_cast<double>(Waypoint.Scale)));
		}

		for (int32 MeshIdx = 0; MeshIdx < UsableMeshCount; ++MeshIdx)
		{
			UInstancedStaticMeshComponent* ISM = WaypointISMComponents[MeshIdx];
			if (!ISM)
			{
				continue;
			}

			const FShiftingTrailWaypointMesh& MeshCfg = TrailDef->WaypointMeshes[MeshIdx];
			if (TransformsByMesh[MeshIdx].IsEmpty() || !MeshCfg.Mesh)
			{
				ISM->ClearInstances();
				ISM->SetVisibility(false);
				continue;
			}

			ISM->SetStaticMesh(MeshCfg.Mesh);
			ISM->SetCastShadow(MeshCfg.bCastShadows);
			ISM->SetCullDistances(0, 0);

			if (MeshCfg.bEnableCollision)
			{
				ISM->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				ISM->SetCollisionObjectType(ECC_WorldStatic);
				ISM->SetCollisionResponseToAllChannels(ECR_Block);
			}
			else
			{
				ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}

			ISM->SetVisibility(true);
			ISM->AddInstances(TransformsByMesh[MeshIdx], false, false);
		}
	}

	if (InDescriptor.TrailPayload.bHasFinalObject)
	{
		SpawnedFinalActor = SpawnFinalObjectActor(InDescriptor, InBiome, ChunkSize);
	}
}

AActor* AShiftingChunkActor::SpawnFinalObjectActor(
	const FChunkDescriptor& InDescriptor,
	const UShiftingBiomeConfig* InBiome,
	double ChunkSize)
{
	UWorld* World = GetWorld();
	const UShiftingTrailDefinition* TrailDef = InDescriptor.TrailPayload.TrailDefinition;
	if (!World || !TrailDef)
	{
		return nullptr;
	}

	const double WorldX = InDescriptor.TrailPayload.FinalObjectWorldPos2D.X;
	const double WorldY = InDescriptor.TrailPayload.FinalObjectWorldPos2D.Y;
	const float GroundZ = FShiftingTerrainSampler::SampleChunkHeight(
		WorldX, WorldY, InDescriptor, ChunkSize, InBiome->TerrainNoise);

	const FVector2D Fwd2D = InDescriptor.TrailPayload.FinalObjectForward2D.GetSafeNormal();
	const double YawRad = FMath::Atan2(Fwd2D.Y, Fwd2D.X);

	FQuat GoalRot = FQuat::Identity;
	if (TrailDef->bAlignFinalObjectToTerrain)
	{
		const FVector Normal = FShiftingTerrainSampler::SampleChunkNormal(
			WorldX, WorldY, InDescriptor, ChunkSize, InBiome->TerrainNoise);
		GoalRot = FQuat::FindBetweenNormals(FVector::UpVector, Normal);
	}
	GoalRot = GoalRot * FQuat(FVector::UpVector, YawRad);

	const FVector GoalLocation(WorldX, WorldY, static_cast<double>(GroundZ + TrailDef->FinalObjectZOffset));
	const FTransform SpawnTransform(GoalRot, GoalLocation);

	AActor* SpawnedGoal = nullptr;

	switch (TrailDef->FinalObjectType)
	{
	case ETrailFinalObjectType::Collectible:
	{
		if (!TrailDef->FinalCollectibleDefinition)
		{
			return nullptr;
		}

		UClass* SpawnClass = (TrailDef->FinalActorClass && TrailDef->FinalActorClass->IsChildOf(AWorldCollectibleActor::StaticClass()))
			? TrailDef->FinalActorClass.Get()
			: AWorldCollectibleActor::StaticClass();

		AWorldCollectibleActor* CollectibleActor = World->SpawnActorDeferred<AWorldCollectibleActor>(
			SpawnClass,
			SpawnTransform,
			this,
			nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

		if (CollectibleActor)
		{
			CollectibleActor->InitializeCollectible(TrailDef->FinalCollectibleDefinition);
			CollectibleActor->FinishSpawning(SpawnTransform);
		}
		SpawnedGoal = CollectibleActor;
		break;
	}

	case ETrailFinalObjectType::InventoryItem:
	{
		if (!TrailDef->FinalInventoryItem.IsValid())
		{
			return nullptr;
		}

		UClass* SpawnClass = (TrailDef->FinalActorClass && TrailDef->FinalActorClass->IsChildOf(AWorldItemActor::StaticClass()))
			? TrailDef->FinalActorClass.Get()
			: AWorldItemActor::StaticClass();

		AWorldItemActor* ItemActor = World->SpawnActorDeferred<AWorldItemActor>(
			SpawnClass,
			SpawnTransform,
			this,
			nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

		if (ItemActor)
		{
			// Disable physics toss so the placed goal item rests cleanly right at the end of the trail.
			ItemActor->InitializeItem(TrailDef->FinalInventoryItem, false);
			ItemActor->FinishSpawning(SpawnTransform);
		}
		SpawnedGoal = ItemActor;
		break;
	}

	case ETrailFinalObjectType::CustomActor:
	{
		if (!TrailDef->FinalActorClass)
		{
			return nullptr;
		}

		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnedGoal = World->SpawnActor<AActor>(TrailDef->FinalActorClass, SpawnTransform, SpawnParams);
		break;
	}

	default:
		return nullptr;
	}

	// Lift the spawned actor so its bottom rests cleanly on top of GroundZ (never half-buried in sloped terrain).
	if (SpawnedGoal)
	{
		FVector BoundsOrigin;
		FVector BoundsExtent;
		SpawnedGoal->GetActorBounds(false, BoundsOrigin, BoundsExtent);
		const double BottomZ = BoundsOrigin.Z - BoundsExtent.Z;
		const double DesiredBottomZ = static_cast<double>(GroundZ + TrailDef->FinalObjectZOffset) + 2.0;
		if (BoundsExtent.Z > KINDA_SMALL_NUMBER && BottomZ < DesiredBottomZ)
		{
			FVector AdjustedLoc = SpawnedGoal->GetActorLocation();
			AdjustedLoc.Z += (DesiredBottomZ - BottomZ);
			SpawnedGoal->SetActorLocation(AdjustedLoc, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	return SpawnedGoal;
}
