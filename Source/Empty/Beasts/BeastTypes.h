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

/** One-shot animation slots */
UENUM(BlueprintType)
enum class EBeastAnimSlot : uint8
{
	Attack,
	HitReact,
	Death,
	Notice
};
