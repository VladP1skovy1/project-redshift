#include "ShiftingWorld/Generation/ShiftingTerrainSampler.h"

float FShiftingTerrainSampler::SampleBaseHeight(double WorldX, double WorldY, const FShiftingNoiseConfig& Noise)
{
	if (Noise.Amplitude <= KINDA_SMALL_NUMBER)
	{
		return 0.0f;
	}

	const int32 SafeOctaves = FMath::Clamp(Noise.Octaves, 1, 8);
	double Frequency = static_cast<double>(Noise.BaseFrequency);
	double OctaveAmplitude = 1.0;
	double TotalValue = 0.0;
	double MaxPossibleAmplitude = 0.0;

	for (int32 Octave = 0; Octave < SafeOctaves; ++Octave)
	{
		const FVector2D SamplePos(
			(WorldX * Frequency) + Noise.NoiseOffset.X + (Octave * 31.7),
			(WorldY * Frequency) + Noise.NoiseOffset.Y + (Octave * 47.3));

		TotalValue += static_cast<double>(FMath::PerlinNoise2D(SamplePos)) * OctaveAmplitude;
		MaxPossibleAmplitude += OctaveAmplitude;

		Frequency *= static_cast<double>(Noise.Lacunarity);
		OctaveAmplitude *= static_cast<double>(Noise.Persistence);
	}

	const double Normalized = (MaxPossibleAmplitude > 0.0) ? (TotalValue / MaxPossibleAmplitude) : 0.0;
	return static_cast<float>(Normalized * static_cast<double>(Noise.Amplitude));
}

float FShiftingTerrainSampler::SampleChunkHeight(
	double WorldX,
	double WorldY,
	const FChunkDescriptor& Descriptor,
	double ChunkSize,
	const FShiftingNoiseConfig& Noise)
{
	const float BaseHeight = SampleBaseHeight(WorldX, WorldY, Noise);
	if (!Descriptor.bFlattenInterior || ChunkSize <= KINDA_SMALL_NUMBER)
	{
		return BaseHeight;
	}

	const double OriginX = static_cast<double>(Descriptor.GridCoord.X) * ChunkSize;
	const double OriginY = static_cast<double>(Descriptor.GridCoord.Y) * ChunkSize;
	const double LocalX = WorldX - OriginX;
	const double LocalY = WorldY - OriginY;

	const double DistToEdgeX = FMath::Min(LocalX, ChunkSize - LocalX);
	const double DistToEdgeY = FMath::Min(LocalY, ChunkSize - LocalY);
	const double DistToNearestEdge = FMath::Min(DistToEdgeX, DistToEdgeY);

	if (DistToNearestEdge <= 0.0)
	{
		return BaseHeight;
	}

	const double SafeMargin = FMath::Clamp(static_cast<double>(Descriptor.FlattenBlendMargin), 1.0, ChunkSize * 0.49);
	const float BlendAlpha = static_cast<float>(FMath::SmoothStep(0.0, SafeMargin, DistToNearestEdge));
	return FMath::Lerp(BaseHeight, Descriptor.FlattenTargetZ, BlendAlpha);
}

FVector FShiftingTerrainSampler::SampleChunkNormal(
	double WorldX,
	double WorldY,
	const FChunkDescriptor& Descriptor,
	double ChunkSize,
	const FShiftingNoiseConfig& Noise,
	double SampleStep)
{
	const double SafeStep = FMath::Max(1.0, SampleStep);

	const float HeightL = SampleChunkHeight(WorldX - SafeStep, WorldY, Descriptor, ChunkSize, Noise);
	const float HeightR = SampleChunkHeight(WorldX + SafeStep, WorldY, Descriptor, ChunkSize, Noise);
	const float HeightD = SampleChunkHeight(WorldX, WorldY - SafeStep, Descriptor, ChunkSize, Noise);
	const float HeightU = SampleChunkHeight(WorldX, WorldY + SafeStep, Descriptor, ChunkSize, Noise);

	const double dHdX = static_cast<double>(HeightR - HeightL) / (2.0 * SafeStep);
	const double dHdY = static_cast<double>(HeightU - HeightD) / (2.0 * SafeStep);

	return FVector(-dHdX, -dHdY, 1.0).GetSafeNormal();
}

FIntPoint FShiftingTerrainSampler::WorldToChunkCoord(const FVector& WorldLocation, double ChunkSize)
{
	if (ChunkSize <= KINDA_SMALL_NUMBER)
	{
		return FIntPoint::ZeroValue;
	}

	return FIntPoint(
		FMath::FloorToInt(WorldLocation.X / ChunkSize),
		FMath::FloorToInt(WorldLocation.Y / ChunkSize));
}

FVector FShiftingTerrainSampler::ChunkCoordToWorldOrigin(const FIntPoint& GridCoord, double ChunkSize)
{
	return FVector(
		static_cast<double>(GridCoord.X) * ChunkSize,
		static_cast<double>(GridCoord.Y) * ChunkSize,
		0.0);
}

FVector FShiftingTerrainSampler::ChunkCoordToWorldCenter(const FIntPoint& GridCoord, double ChunkSize)
{
	const double HalfChunk = ChunkSize * 0.5;
	return FVector(
		(static_cast<double>(GridCoord.X) * ChunkSize) + HalfChunk,
		(static_cast<double>(GridCoord.Y) * ChunkSize) + HalfChunk,
		0.0);
}
