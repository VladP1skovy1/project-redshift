// Path on the level that beasts follow

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BeastPatrolRoute.generated.h"

class USplineComponent;

UENUM(BlueprintType)
enum class EBeastPatrolMode : uint8
{
	/** After the last point go back to the first one */
	Loop,

	/** After the last point walk the route backwards */
	PingPong
};

/**
 *  Place on the level and edit the spline points (select a point, Alt+drag to add new ones).
 *  Then pick it in a beast's "Patrol Route" (Idle Movement = Patrol Route).
 *  Beasts walk from spline point to spline point.
 */
UCLASS()
class EMPTY_API ABeastPatrolRoute : public AActor
{
	GENERATED_BODY()

public:

	ABeastPatrolRoute();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Patrol Route")
	TObjectPtr<USplineComponent> Route;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Patrol Route")
	EBeastPatrolMode Mode = EBeastPatrolMode::Loop;

	/** Seconds a beast waits at each point */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Patrol Route", meta=(ClampMin=0, Units="s"))
	float WaitTimeMin = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Patrol Route", meta=(ClampMin=0, Units="s"))
	float WaitTimeMax = 2.0f;

	UFUNCTION(BlueprintPure, Category="Patrol Route")
	int32 GetNumPoints() const;

	UFUNCTION(BlueprintPure, Category="Patrol Route")
	FVector GetPoint(int32 Index) const;

	/** Index of the point closest to Location */
	UFUNCTION(BlueprintPure, Category="Patrol Route")
	int32 FindClosestPoint(const FVector& Location) const;

	/** Next point index following the patrol mode. Direction is +1/-1 and may be flipped (ping-pong) */
	int32 GetNextIndex(int32 Current, int32& InOutDirection) const;
};
