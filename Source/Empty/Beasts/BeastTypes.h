// Shared types for beasts (animals and monsters)

#pragma once

#include "CoreMinimal.h"
#include "BeastTypes.generated.h"

class UAnimSequenceBase;

/**
 *  All animations a beast can use. Every slot is optional:
 *  missing animations are replaced by procedural placeholders in code.
 *  Slots accept both Anim Sequences and Anim Montages.
 */
USTRUCT(BlueprintType)
struct EMPTY_API FBeastAnimationSet
{
	GENERATED_BODY()

	/** Standing still (looped). Fallback: no animation */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation")
	TObjectPtr<UAnimSequenceBase> Idle;

	/** Walking (looped). Fallback: Idle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation")
	TObjectPtr<UAnimSequenceBase> Walk;

	/** Running (looped). Fallback: Walk played faster */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation")
	TObjectPtr<UAnimSequenceBase> Run;

	/** Movement speed (cm/s) at which the Walk animation looks right. Used to scale play rate so feet don't slide */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation", meta=(ClampMin=1, Units="CentimetersPerSecond"))
	float WalkAnimSpeed = 150.0f;

	/** Movement speed (cm/s) at which the Run animation looks right */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation", meta=(ClampMin=1, Units="CentimetersPerSecond"))
	float RunAnimSpeed = 450.0f;

	/** Attacks, one is picked at random. Fallback: procedural lunge */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation")
	TArray<TObjectPtr<UAnimSequenceBase>> Attacks;

	/** Played when taking damage. Fallback: color flash on the placeholder box */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation")
	TObjectPtr<UAnimSequenceBase> HitReact;

	/** Played on death, the beast disappears when it ends. Fallback: disappears immediately */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation")
	TObjectPtr<UAnimSequenceBase> Death;

	/** Played when the beast notices the player (roar, raise head...). Fallback: short pause */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Animation")
	TObjectPtr<UAnimSequenceBase> Notice;
};

/** What the beast does while nothing is happening */
UENUM(BlueprintType)
enum class EBeastIdleMovement : uint8
{
	/** Stands at its spawn point (walks back there after fleeing/chasing) */
	Stationary,

	/** Walks to random points within Wander Radius around its spawn point */
	WanderAroundHome,

	/** Walks to random points inside a Beast Roam Area placed on the level */
	WanderInArea,

	/** Follows a Beast Patrol Route placed on the level */
	PatrolRoute
};

/** How the beast reacts to the player */
UENUM(BlueprintType)
enum class EBeastTemperament : uint8
{
	/** Runs away as soon as it sees the player (or gets hit) */
	Skittish,

	/** Ignores the player, runs away when hit */
	Passive,

	/** Ignores the player, fights back when hit */
	Defensive,

	/** Attacks the player on sight */
	Aggressive
};

/** When an aggressive beast stops chasing the player */
UENUM(BlueprintType)
enum class EBeastGiveUpMode : uint8
{
	/** Gives up after not seeing the player for Lose Sight Give Up Time seconds (goes to the last seen spot meanwhile) */
	LostSightForTime,

	/** Gives up as soon as the player is further than Give Up Radius */
	OutOfRadius
};

/** Current AI state */
UENUM(BlueprintType)
enum class EBeastAIState : uint8
{
	/** Doing its idle movement */
	Idle,

	/** Walking back to its home / area / route */
	Return,

	/** Running away from the player */
	Flee,

	/** Going after the player */
	Chase,

	/** Hitting the player */
	Attack,

	Dead
};

UENUM(BlueprintType)
enum class EBeastHerdReaction : uint8
{
	Individual,
	LeaderDefends
};

/** One-shot animation slots */
UENUM(BlueprintType)
enum class EBeastAnimSlot : uint8
{
	Attack,
	HitReact,
	Death,
	Notice
};
