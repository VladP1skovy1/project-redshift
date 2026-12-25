#include "ShiftingWorld/Actors/ShiftingChunkActor.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "ShiftingWorld/Data/ShiftingBiomeConfig.h"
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

	// Create additional HISM components if needed.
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

	// Configure active layers and hide any surplus HISM components.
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

	CurrentDescriptor = InDescriptor;
	LastRebuildTime = CurrentWorldTime;
	++RebuildCount;

	const FVector ChunkOrigin = FShiftingTerrainSampler::ChunkCoordToWorldOrigin(InDescriptor.GridCoord, ChunkSize);
	SetActorLocation(ChunkOrigin, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorHiddenInGame(false);

	ConfigureForBiome(InBiome);
	BuildTerrainMesh(InDescriptor, InBiome, ChunkSize, GridResolution);
	PopulatePropLayers(InDescriptor, InBiome, ChunkSize);
}

void AShiftingChunkActor::DeactivateToPool()
{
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

	// Matches UE UKismetProceduralMeshLibrary::CreateGridMeshWelded upward-facing (+Z) winding.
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

			// Project +X tangent onto the surface tangent plane for clean normal-mapped lighting.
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

			if (bCheckSpacing)
			{
				const FVector2D CandidatePos(LocalX, LocalY);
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
