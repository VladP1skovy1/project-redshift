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
class ABeastRoamArea;
class ABeastPatrolRoute;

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

	// ---------- Behavior ----------

	/** How the beast reacts to the player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior")
	EBeastTemperament Temperament = EBeastTemperament::Passive;

	/** How far the beast runs in one go when fleeing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Flee", meta=(ClampMin=200, Units="cm", EditCondition="Temperament == EBeastTemperament::Skittish || Temperament == EBeastTemperament::Passive", EditConditionHides))
	float FleeDistance = 1500.0f;

	/** Keeps running until the player is at least this far away */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Flee", meta=(ClampMin=0, Units="cm", EditCondition="Temperament == EBeastTemperament::Skittish || Temperament == EBeastTemperament::Passive", EditConditionHides))
	float FleeSafeDistance = 2000.0f;

	/** Seconds without being scared (seen / hit) before the beast calms down and walks back home */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Flee", meta=(ClampMin=0, Units="s", EditCondition="Temperament == EBeastTemperament::Skittish || Temperament == EBeastTemperament::Passive", EditConditionHides))
	float FleeCalmDownTime = 5.0f;

	// ---------- Combat (Defensive / Aggressive) ----------

	/** Damage dealt by one attack */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Combat", meta=(ClampMin=0, EditCondition="Temperament == EBeastTemperament::Defensive || Temperament == EBeastTemperament::Aggressive", EditConditionHides))
	float AttackDamage = 20.0f;

	/** How close (body to body) the player must be to get hit */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Combat", meta=(ClampMin=0, Units="cm", EditCondition="Temperament == EBeastTemperament::Defensive || Temperament == EBeastTemperament::Aggressive", EditConditionHides))
	float AttackRange = 100.0f;

	/** Time from the start of the swing to the moment damage is dealt (the player can dodge) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Combat", meta=(ClampMin=0, Units="s", EditCondition="Temperament == EBeastTemperament::Defensive || Temperament == EBeastTemperament::Aggressive", EditConditionHides))
	float AttackHitDelay = 0.4f;

	/** Minimum time between two attacks */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Combat", meta=(ClampMin=0.1, Units="s", EditCondition="Temperament == EBeastTemperament::Defensive || Temperament == EBeastTemperament::Aggressive", EditConditionHides))
	float AttackCooldown = 1.5f;

	/** The beast must face the player within this angle to attack */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Combat", meta=(ClampMin=5, ClampMax=180, Units="deg", EditCondition="Temperament == EBeastTemperament::Defensive || Temperament == EBeastTemperament::Aggressive", EditConditionHides))
	float AttackFacingAngle = 45.0f;

	/** Optional damage type (for resistances, death messages...) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Combat", meta=(EditCondition="Temperament == EBeastTemperament::Defensive || Temperament == EBeastTemperament::Aggressive", EditConditionHides))
	TSubclassOf<UDamageType> AttackDamageType;

	/** Aggressive: play the Notice animation (roar) before running at the player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Combat", meta=(EditCondition="Temperament == EBeastTemperament::Aggressive", EditConditionHides))
	bool bNoticeBeforeChase = true;

	/** Defensive: stops fighting this many seconds after the last time it was hit (0 = never) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Give Up", meta=(ClampMin=0, Units="s", EditCondition="Temperament == EBeastTemperament::Defensive", EditConditionHides))
	float DefensiveGiveUpTime = 10.0f;

	/** Defensive: stops chasing when it gets this far from home (0 = never) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Give Up", meta=(ClampMin=0, Units="cm", EditCondition="Temperament == EBeastTemperament::Defensive", EditConditionHides))
	float DefensiveMaxDistanceFromHome = 2500.0f;

	/** Aggressive: what makes it stop chasing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Give Up", meta=(EditCondition="Temperament == EBeastTemperament::Aggressive", EditConditionHides))
	EBeastGiveUpMode AggressiveGiveUpMode = EBeastGiveUpMode::LostSightForTime;

	/** Aggressive: seconds without seeing the player before giving up (counted from the moment it lost sight) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Give Up", meta=(ClampMin=0, Units="s", EditCondition="Temperament == EBeastTemperament::Aggressive && AggressiveGiveUpMode == EBeastGiveUpMode::LostSightForTime", EditConditionHides))
	float LoseSightGiveUpTime = 5.0f;

	/** Aggressive: gives up when the player is further than this */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Behavior|Give Up", meta=(ClampMin=0, Units="cm", EditCondition="Temperament == EBeastTemperament::Aggressive && AggressiveGiveUpMode == EBeastGiveUpMode::OutOfRadius", EditConditionHides))
	float GiveUpRadius = 3000.0f;

	/** Called by the AI when an attack lands */
	void NotifyAttackHit(AActor* Victim);

	/** Stops a playing one-shot animation (attack, hit...) and goes back to locomotion */
	void StopBeastOneShot();

	// ---------- Idle movement ----------

	/** What the beast does while nothing is happening */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Idle Movement")
	EBeastIdleMovement IdleMovement = EBeastIdleMovement::WanderAroundHome;

	/** How far from its spawn point the beast wanders */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Idle Movement", meta=(ClampMin=100, Units="cm", EditCondition="IdleMovement == EBeastIdleMovement::WanderAroundHome", EditConditionHides))
	float WanderRadius = 800.0f;

	/** Area to wander in. Select the beast on the level and pick a Beast Roam Area actor */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Beast|Idle Movement", meta=(EditCondition="IdleMovement == EBeastIdleMovement::WanderInArea", EditConditionHides))
	TObjectPtr<ABeastRoamArea> RoamArea;

	/** Route to follow. Select the beast on the level and pick a Beast Patrol Route actor */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Beast|Idle Movement", meta=(EditCondition="IdleMovement == EBeastIdleMovement::PatrolRoute", EditConditionHides))
	TObjectPtr<ABeastPatrolRoute> PatrolRoute;

	/** Pause between wander walks (random between min and max) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Idle Movement", meta=(ClampMin=0, Units="s", EditCondition="IdleMovement == EBeastIdleMovement::WanderAroundHome || IdleMovement == EBeastIdleMovement::WanderInArea", EditConditionHides))
	float WanderWaitMin = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Idle Movement", meta=(ClampMin=0, Units="s", EditCondition="IdleMovement == EBeastIdleMovement::WanderAroundHome || IdleMovement == EBeastIdleMovement::WanderInArea", EditConditionHides))
	float WanderWaitMax = 6.0f;

	/** Where the beast was placed / spawned */
	UFUNCTION(BlueprintPure, Category="Beast|Idle Movement")
	FVector GetHomeLocation() const { return HomeLocation; }

	UFUNCTION(BlueprintPure, Category="Beast|Idle Movement")
	FRotator GetHomeRotation() const { return HomeRotation; }

	// ---------- Herd ----------

	/** Follow this beast (the herd leader) instead of doing own idle movement. Pick it on the level. Leave empty on the leader itself */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Beast|Herd")
	TObjectPtr<ABeastCharacter> HerdLeader;

	/** Closest a follower stands to the leader */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Herd", meta=(ClampMin=50, Units="cm"))
	float HerdMinDistance = 250.0f;

	/** Furthest a follower stands from the leader (how wide the herd is) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Herd", meta=(ClampMin=100, Units="cm"))
	float HerdSpread = 700.0f;

	/** A follower further than this from its spot runs to catch up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Herd", meta=(ClampMin=100, Units="cm"))
	float HerdCatchUpDistance = 1000.0f;

	/** Followers pick a new spot around the leader every few seconds (random between min and max) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Herd", meta=(ClampMin=0, Units="s"))
	float HerdShuffleTimeMin = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Herd", meta=(ClampMin=0, Units="s"))
	float HerdShuffleTimeMax = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Herd")
	EBeastHerdReaction HerdReaction = EBeastHerdReaction::Individual;

	/** Valid living leader this beast follows, or null */
	ABeastCharacter* GetValidHerdLeader() const;

	/** When a leader dies, one of its followers becomes the new leader and the others follow it */
	static ABeastCharacter* ElectNewHerdLeader(ABeastCharacter* OldLeader);

	// ---------- Perception ----------

	/** Distance at which the beast notices the player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Perception", meta=(ClampMin=0, Units="cm"))
	float SightRadius = 1500.0f;

	/** Once noticed, the player is seen until this distance (should be a bit bigger than Sight Radius) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Perception", meta=(ClampMin=0, Units="cm"))
	float LoseSightRadius = 2000.0f;

	/** Field of view: angle from the forward direction to each side (70 = 140 degree cone). 180 = sees all around */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Beast|Perception", meta=(ClampMin=1, ClampMax=180, Units="deg"))
	float VisionHalfAngle = 70.0f;

	/** Called by the AI when the player is spotted / lost from sight */
	void NotifyTargetSpotted(AActor* Target);
	void NotifyTargetLost(AActor* Target);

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

	/** The player came into view */
	UFUNCTION(BlueprintImplementableEvent, Category="Beast", meta=(DisplayName="On Target Spotted"))
	void BP_OnTargetSpotted(AActor* Target);

	/** The player went out of view */
	UFUNCTION(BlueprintImplementableEvent, Category="Beast", meta=(DisplayName="On Target Lost"))
	void BP_OnTargetLost(AActor* Target);

	/** An attack hit the player (sounds, camera shake...) */
	UFUNCTION(BlueprintImplementableEvent, Category="Beast", meta=(DisplayName="On Attack Hit"))
	void BP_OnAttackHit(AActor* Victim);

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
	FVector HomeLocation = FVector::ZeroVector;
	FRotator HomeRotation = FRotator::ZeroRotator;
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
