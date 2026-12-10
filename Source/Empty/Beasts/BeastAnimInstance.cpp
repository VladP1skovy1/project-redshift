// Base class for beast Animation Blueprints

#include "Beasts/BeastAnimInstance.h"
#include "Beasts/BeastCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"

void UBeastAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	Beast = Cast<ABeastCharacter>(TryGetPawnOwner());
}

void UBeastAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (!Beast)
	{
		Beast = Cast<ABeastCharacter>(TryGetPawnOwner());
		if (!Beast)
		{
			return;
		}
	}

	const FVector Velocity = Beast->GetVelocity();
	Speed = Velocity.Size2D();
	Direction = Speed > 1.0f ? FRotator::NormalizeAxis(Velocity.Rotation().Yaw - Beast->GetActorRotation().Yaw) : 0.0f;
	bIsMoving = Speed > 5.0f;
	bIsFalling = Beast->GetCharacterMovement() && Beast->GetCharacterMovement()->IsFalling();
	bIsDead = Beast->IsDead();

	const float WalkSpeed = FMath::Max(1.0f, Beast->WalkSpeed);
	const float RunSpeed = FMath::Max(WalkSpeed + 1.0f, Beast->RunSpeed);
	LocomotionAlpha = Speed <= WalkSpeed
		? Speed / WalkSpeed
		: 1.0f + (Speed - WalkSpeed) / (RunSpeed - WalkSpeed);
}
