// Base class for all animals and monsters

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Beasts/BeastTypes.h"
#include "BeastCharacter.generated.h"

class UHealthComponent;
class ULootDropComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UAnimSequenceBase;
class AController;
class UDamageType;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBeastDied, ABeastCharacter*, Beast, AController*, Killer);

/**
 *  Base class for every creature: animals and monsters.
 *  Handles health, loot, hit reactions, death and animation playback with placeholders,
 *  so a beast is fully playable as a colored box before it gets a model.
 *
 *  Animation works in two modes:
 *   - Simple mode (no Anim Class on the mesh): the code plays the sequences from Animations directly.
 *   - AnimBP mode (Anim Class set, ideally a child of UBeastAnimInstance): locomotion comes from the AnimBP,
 *     one-shots (attack, hit, death, notice) are played in the "DefaultSlot" slot.
 *  Any missing animation falls back to a procedural placeholder.
 */
UCLASS(Abstract, Blueprintable)
class EMPTY_API ABeastCharacter : public ACharacter
{
	GENERATED_BODY()

public:

	ABeastCharacter(const FObjectInitializer& ObjectInitializer);

	// ---------- Components ----------

	/** Colored box shown while the beast has no skeletal mesh. Hidden automatically once a mesh is assigned */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UStaticMeshComponent> PlaceholderMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<UHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components")
	TObjectPtr<ULootDropComponent> LootDrop;

	// ---------- Identity ----------

	/** Name shown in UI / debug */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast")
	FText DisplayName;

	/** Color of the placeholder box (so different beasts are easy to tell apart) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Placeholder")
	FLinearColor PlaceholderColor = FLinearColor(0.45f, 0.3f, 0.2f);

	// ---------- Movement ----------

	/** Calm walking speed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Movement", meta=(ClampMin=0, Units="CentimetersPerSecond"))
	float WalkSpeed = 150.0f;

	/** Running speed (fleeing / chasing) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Movement", meta=(ClampMin=0, Units="CentimetersPerSecond"))
	float RunSpeed = 450.0f;

	/** How fast the beast turns towards its movement direction (degrees per second) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Movement", meta=(ClampMin=0))
	float TurnRate = 360.0f;

	/** Switch between walking and running speed */
	UFUNCTION(BlueprintCallable, Category="Beast|Movement")
	void SetRunning(bool bRun);

	UFUNCTION(BlueprintPure, Category="Beast|Movement")
	bool IsRunning() const { return bRunning; }

	// ---------- Animation ----------

	/** All animations (every slot optional) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Animation")
	FBeastAnimationSet Animations;

	/** Slot used for one-shot animations in AnimBP mode */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Animation")
	FName OneShotSlotName = FName("DefaultSlot");

	/**
	 *  Plays a one-shot animation. Returns its duration in seconds,
	 *  or 0 if there is no animation for this slot (caller should use a fallback).
	 */
	UFUNCTION(BlueprintCallable, Category="Beast|Animation")
	float PlayBeastAnimation(EBeastAnimSlot Slot, float PlayRate = 1.0f);

	// ---------- Hit reaction ----------

	/** Placeholder hit feedback: flash this color (box placeholder) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Hit Reaction")
	FLinearColor HitFlashColor = FLinearColor(1.0f, 0.1f, 0.05f);

	/** Optional overlay material for the real mesh flash (e.g. translucent red). Empty = no flash on the real mesh */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Hit Reaction")
	TObjectPtr<UMaterialInterface> HitFlashOverlayMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Hit Reaction", meta=(ClampMin=0, Units="s"))
	float HitFlashDuration = 0.12f;

	/** Don't play the hit react animation more often than this */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Hit Reaction", meta=(ClampMin=0, Units="s"))
	float HitReactCooldown = 0.5f;

	// ---------- Death ----------
	// On death the Death animation plays (if set) and the beast disappears when it ends.
	// Without a Death animation the beast disappears immediately.

	/** Called when the beast dies */
	UPROPERTY(BlueprintAssignable, Category="Beast")
	FOnBeastDied OnBeastDied;

	UFUNCTION(BlueprintPure, Category="Beast")
	bool IsDead() const { return bDead; }

	/** Kills the beast (same as dropping health to 0) */
	UFUNCTION(BlueprintCallable, Category="Beast")
	void Kill(AController* Killer = nullptr);

protected:

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Called on every accepted hit */
	UFUNCTION()
	void HandleDamaged(UHealthComponent* HealthComponent, float DamageAmount, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	void HandleDeath(UHealthComponent* HealthComponent, AController* Killer, AActor* DamageCauser);

	/** Override in subclasses / AI to react to being hit (flee, fight back...) */
	virtual void OnHit(float DamageAmount, AController* InstigatedBy, AActor* DamageCauser);

	/** Override in subclasses to add death behavior. Call Super */
	virtual void OnDeath(AController* Killer, AActor* DamageCauser);

	// ---------- Blueprint hooks (sounds, VFX, custom visuals) ----------

	UFUNCTION(BlueprintImplementableEvent, Category="Beast", meta=(DisplayName="On Hit"))
	void BP_OnHit(float DamageAmount, FVector HitDirection, AController* InstigatedBy);

	UFUNCTION(BlueprintImplementableEvent, Category="Beast", meta=(DisplayName="On Death"))
	void BP_OnDeath(AController* Killer);

	// ---------- Internals ----------

	bool HasRealMesh() const;
	bool UsesAnimBlueprint() const;
	void RefreshPlaceholder();
	UAnimSequenceBase* GetAnimForSlot(EBeastAnimSlot Slot) const;

	void UpdateSimpleLocomotion();
	void PlaySimpleLoop(UAnimSequenceBase* Anim, float PlayRate);
	void OnSimpleOneShotFinished();

	void FlashHit();
	void EndHitFlash();

	void RemoveCorpse();

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PlaceholderMID;

	bool bDead = false;
	bool bRunning = false;

	// simple animation mode state
	TObjectPtr<UAnimSequenceBase> CurrentLoopAnim;
	bool bSimpleOneShotPlaying = false;
	bool bHoldLastFrame = false;
	FTimerHandle SimpleOneShotTimer;

	float LastHitReactTime = -100.0f;
	FTimerHandle HitFlashTimer;
	FTimerHandle CorpseTimer;
};
