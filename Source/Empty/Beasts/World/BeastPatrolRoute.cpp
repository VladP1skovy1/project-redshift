// Path on the level that beasts follow

#include "Beasts/World/BeastPatrolRoute.h"
#include "Components/SplineComponent.h"

ABeastPatrolRoute::ABeastPatrolRoute()
{
	PrimaryActorTick.bCanEverTick = false;

	Route = CreateDefaultSubobject<USplineComponent>(TEXT("Route"));
	RootComponent = Route;
	Route->SetClosedLoop(false);
	Route->SetHiddenInGame(true);
	Route->SetCanEverAffectNavigation(false);
#if WITH_EDITORONLY_DATA
	Route->EditorUnselectedSplineSegmentColor = FLinearColor(0.2f, 0.6f, 1.0f);
	Route->bShouldVisualizeScale = false;
#endif

	// start with a simple 3-point route
	Route->ClearSplinePoints(false);
	Route->AddSplinePoint(FVector(0.0f, 0.0f, 0.0f), ESplineCoordinateSpace::Local, false);
	Route->AddSplinePoint(FVector(600.0f, 0.0f, 0.0f), ESplineCoordinateSpace::Local, false);
	Route->AddSplinePoint(FVector(600.0f, 600.0f, 0.0f), ESplineCoordinateSpace::Local, false);
	Route->SetSplinePointType(0, ESplinePointType::Linear, false);
	Route->SetSplinePointType(1, ESplinePointType::Linear, false);
	Route->SetSplinePointType(2, ESplinePointType::Linear, false);
	Route->UpdateSpline();
}

int32 ABeastPatrolRoute::GetNumPoints() const
{
	return Route->GetNumberOfSplinePoints();
}

FVector ABeastPatrolRoute::GetPoint(int32 Index) const
{
	const int32 Num = GetNumPoints();
	return Num > 0 ? Route->GetLocationAtSplinePoint(FMath::Clamp(Index, 0, Num - 1), ESplineCoordinateSpace::World) : GetActorLocation();
}

int32 ABeastPatrolRoute::FindClosestPoint(const FVector& Location) const
{
	int32 Best = 0;
	float BestDistSq = TNumericLimits<float>::Max();

	for (int32 Index = 0; Index < GetNumPoints(); ++Index)
	{
		const float DistSq = FVector::DistSquared2D(GetPoint(Index), Location);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Index;
		}
	}

	return Best;
}

int32 ABeastPatrolRoute::GetNextIndex(int32 Current, int32& InOutDirection) const
{
	const int32 Num = GetNumPoints();
	if (Num <= 1)
	{
		return 0;
	}

	if (Mode == EBeastPatrolMode::Loop)
	{
		InOutDirection = 1;
		return (Current + 1) % Num;
	}

	// ping-pong: bounce at both ends
	int32 Next = Current + InOutDirection;
	if (Next < 0 || Next >= Num)
	{
		InOutDirection = -InOutDirection;
		Next = Current + InOutDirection;
	}

	return FMath::Clamp(Next, 0, Num - 1);
}
