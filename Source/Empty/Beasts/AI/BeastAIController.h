// AI brain for beasts: perception + state machine

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "Beasts/BeastTypes.h"
#include "BeastAIController.generated.h"

class ABeastCharacter;
class UAIPerceptionComponent;
class UAISenseConfig_Sight;

/**
 *  Simple state machine AI for animals and monsters.
 *  All behavior settings live on the beast (ABeastCharacter), this class only executes them.
 *  Console: "Beasts.Debug 1" draws state, sight and movement goals above every beast.
 */
UCLASS()
class EMPTY_API ABeastAIController : public AAIController
{
	GENERATED_BODY()

public:

	ABeastAIController(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintPure, Category="Beast AI")
	EBeastAIState GetState() const { return State; }

	/** Player the beast currently knows about (may be null) */
	UFUNCTION(BlueprintPure, Category="Beast AI")
	AActor* GetTarget() const { return Target.Get(); }

	/** True while the target is in sight */
	UFUNCTION(BlueprintPure, Category="Beast AI")
	bool CanSeeTarget() const { return bTargetVisible; }

	/** Where the target was last seen */
	UFUNCTION(BlueprintPure, Category="Beast AI")
	FVector GetLastKnownTargetLocation() const { return LastKnownTargetLocation; }

	/** Stop whatever the beast does and walk back to its idle behavior */
	UFUNCTION(BlueprintCallable, Category="Beast AI")
	void ReturnToIdle();

	/** Called by the beast when it takes damage. Attacker may be null */
	void HandleBeastDamaged(AActor* Attacker);

	/** Start running away from the given actor */
	UFUNCTION(BlueprintCallable, Category="Beast AI")
	void StartFlee(AActor* From);

	/** Start chasing and attacking the given actor */
	UFUNCTION(BlueprintCallable, Category="Beast AI")
	void StartChase(AActor* NewTarget, bool bPlayNotice = false);

	void DefendHerd(AActor* Attacker);

protected:

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result) override;

	UFUNCTION()
	void HandleTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);

	/** Reactions, extended in the next steps (flee, chase...) */
	virtual void OnTargetSpotted(AActor* NewTarget);
	virtual void OnTargetLost(AActor* LostTarget);

	void SetState(EBeastAIState NewState);
	void ApplyPerceptionSettings();

	// idle behavior
	void StartIdleBehavior();
	void ContinueIdle();
	void WaitThenContinueIdle(float MinTime, float MaxTime);
	bool PickWanderPoint(FVector& OutLocation) const;
	void MoveToNextPatrolPoint();
	void UpdateStationaryFacing(float DeltaSeconds);

	// returning
	bool GetReturnPoint(FVector& OutLocation);

	// herd (following a leader)
	bool IsHerdFollower() const;
	void RaiseHerdAlarm(AActor* Attacker);
	void UpdateHerdFollow();
	void PickHerdSpot();

	// fleeing
	void UpdateFlee();
	void FleeFurther();
	bool PickFleePoint(const FVector& ThreatLocation, FVector& OutLocation) const;
	bool IsThreatTooClose() const;
	FVector GetThreatLocation() const;

	// chasing / attacking
	void UpdateChase(float DeltaSeconds);
	bool ShouldGiveUpChase() const;
	void GiveUpChase();
	void StartAttack();
	void PerformAttackHit();
	void FinishAttack();
	void FaceActor(const AActor* Actor, float DeltaSeconds);
	bool IsFacing(const AActor* Actor, float MaxAngle) const;
	float GetBodyDistance(const AActor* Actor) const;
	static bool IsTargetAlive(const AActor* Actor);

	bool MoveToPoint(const FVector& Location, float AcceptanceRadius = 50.0f);
	EBeastIdleMovement GetEffectiveIdleMovement() const;

	void DrawDebug() const;

	void EvaluateSight();
	bool IsInsideVision(const AActor* Actor, float Radius) const;
	bool IsWithinVerticalReach(const AActor* Actor) const;

	UPROPERTY(VisibleAnywhere, Category="Beast AI")
	TObjectPtr<UAIPerceptionComponent> BeastPerception;

	UPROPERTY()
	TObjectPtr<UAISenseConfig_Sight> SightConfig;

	UPROPERTY(Transient)
	TObjectPtr<ABeastCharacter> Beast;

	EBeastAIState State = EBeastAIState::Idle;

	TWeakObjectPtr<AActor> Target;
	bool bTargetVisible = false;
	TWeakObjectPtr<AActor> PerceivedActor;
	bool bPerceivedByEngine = false;
	FVector LastKnownTargetLocation = FVector::ZeroVector;
	float LastSeenTime = -1000.0f;

	FTimerHandle IdleTimer;
	bool bIdleWaiting = false;
	int32 PatrolIndex = -1;
	int32 PatrolDirection = 1;

	// flee state
	TWeakObjectPtr<AActor> Threat;
	FVector LastThreatLocation = FVector::ZeroVector;
	float LastScareTime = -1000.0f;
	float NextFleeRepickTime = 0.0f;

	// herd state
	FVector HerdSpotOffset = FVector::ZeroVector;
	float NextHerdShuffleTime = 0.0f;
	float NextHerdUpdateTime = 0.0f;

	// chase state
	float LastProvokeTime = -1000.0f;
	float NoticeEndTime = 0.0f;
	float NextAttackTime = 0.0f;
	float ReaggroAllowedTime = 0.0f;
	bool bAttacking = false;
	bool bMovingToActor = false;
	FTimerHandle AttackHitTimer;
	FTimerHandle AttackEndTimer;

	bool bHasMoveGoal = false;
	FVector MoveGoal = FVector::ZeroVector;
};
