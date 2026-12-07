// Box on the level inside which beasts wander

#include "Beasts/World/BeastRoamArea.h"
#include "Components/BoxComponent.h"
#include "NavigationSystem.h"

ABeastRoamArea::ABeastRoamArea()
{
	PrimaryActorTick.bCanEverTick = false;

	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	RootComponent = Area;
	Area->SetBoxExtent(FVector(1000.0f, 1000.0f, 200.0f));
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->SetCanEverAffectNavigation(false);
	Area->ShapeColor = FColor(80, 200, 80);
	Area->SetLineThickness(4.0f);
	Area->SetHiddenInGame(true);
}

bool ABeastRoamArea::GetRandomPoint(FVector& OutLocation) const
{
	const UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!NavSys)
	{
		return false;
	}

	const FVector Extent = Area->GetUnscaledBoxExtent();
	const FTransform& BoxTransform = Area->GetComponentTransform();

	// a few attempts: the random point may land outside the nav mesh (walls, holes)
	for (int32 Attempt = 0; Attempt < 10; ++Attempt)
	{
		const FVector Local(FMath::FRandRange(-Extent.X, Extent.X), FMath::FRandRange(-Extent.Y, Extent.Y), 0.0f);
		const FVector World = BoxTransform.TransformPosition(Local);

		FNavLocation NavLocation;
		if (NavSys->ProjectPointToNavigation(World, NavLocation, FVector(100.0f, 100.0f, Extent.Z * BoxTransform.GetScale3D().Z + 500.0f)))
		{
			if (ContainsLocation(NavLocation.Location))
			{
				OutLocation = NavLocation.Location;
				return true;
			}
		}
	}

	return false;
}

bool ABeastRoamArea::ContainsLocation(const FVector& Location) const
{
	const FVector Local = Area->GetComponentTransform().InverseTransformPosition(Location);
	const FVector Extent = Area->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y;
}
