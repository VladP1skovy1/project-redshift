// Box on the level inside which beasts wander

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BeastRoamArea.generated.h"

class UBoxComponent;

/**
 *  Place on the level, scale the box, then pick it in a beast's "Roam Area"
 *  (Idle Movement = Wander In Area). Several beasts can share one area.
 */
UCLASS()
class EMPTY_API ABeastRoamArea : public AActor
{
	GENERATED_BODY()

public:

	ABeastRoamArea();

	/** The area. Only its shape matters, it has no collision */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Roam Area")
	TObjectPtr<UBoxComponent> Area;

	/** Finds a random walkable point inside the area. Returns false if none was found */
	UFUNCTION(BlueprintCallable, Category="Roam Area")
	bool GetRandomPoint(FVector& OutLocation) const;

	/** True if the location is inside the box (ignoring height) */
	UFUNCTION(BlueprintPure, Category="Roam Area")
	bool ContainsLocation(const FVector& Location) const;
};
