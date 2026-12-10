// Base class for beast Animation Blueprints

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "BeastAnimInstance.generated.h"

class ABeastCharacter;

/**
 *  Optional C++ parent for beast AnimBPs (ABP_Bear etc.).
 *  Fills in the variables below every frame, so the AnimBP graph only needs
 *  a locomotion Blend Space driven by Speed and a "DefaultSlot" Slot node for one-shot animations.
 *  Beasts also work without any AnimBP (see ABeastCharacter "simple animation mode").
 */
UCLASS()
class EMPTY_API UBeastAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:

	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** Horizontal speed in cm/s */
	UPROPERTY(BlueprintReadOnly, Category="Beast")
	float Speed = 0.0f;

	/** Movement direction relative to facing, -180..180 */
	UPROPERTY(BlueprintReadOnly, Category="Beast")
	float Direction = 0.0f;

	/** Speed normalized: 0 = standing, 1 = walk speed, 2 = run speed */
	UPROPERTY(BlueprintReadOnly, Category="Beast")
	float LocomotionAlpha = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category="Beast")
	bool bIsMoving = false;

	UPROPERTY(BlueprintReadOnly, Category="Beast")
	bool bIsFalling = false;

	UPROPERTY(BlueprintReadOnly, Category="Beast")
	bool bIsDead = false;

	UPROPERTY(BlueprintReadOnly, Category="Beast")
	TObjectPtr<ABeastCharacter> Beast;
};
