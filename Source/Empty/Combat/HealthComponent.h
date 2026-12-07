// Health component: tracks hit points for any actor (beasts, breakable props, etc.)

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HealthComponent.generated.h"

class UHealthComponent;
class UDamageType;
class AController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(FOnHealthDamaged, UHealthComponent*, HealthComponent, float, DamageAmount, const UDamageType*, DamageType, AController*, InstigatedBy, AActor*, DamageCauser);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnHealthChanged, UHealthComponent*, HealthComponent, float, NewHealth, float, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnHealthDeath, UHealthComponent*, HealthComponent, AController*, Killer, AActor*, DamageCauser);

/** C++ only death event, always broadcast BEFORE the Blueprint OnDeath (so loot etc. runs even if BP destroys the actor) */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnHealthDeathNative, UHealthComponent*, AController*, AActor*);

/**
 *  Reusable hit point container.
 *  Listens to the owner's OnTakeAnyDamage / OnTakePointDamage, so anything that calls
 *  UGameplayStatics::ApplyDamage / ApplyPointDamage (melee, bullets, explosions) just works.
 *  The component never destroys its owner: the owner reacts to OnDeath.
 */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class EMPTY_API UHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UHealthComponent();

	// ---------- Settings ----------

	/** Maximum hit points */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health", meta=(ClampMin=1))
	float MaxHealth = 100.0f;

	/** Health at BeginPlay as a fraction of MaxHealth */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Health", meta=(ClampMin=0, ClampMax=1))
	float StartHealthFraction = 1.0f;

	/** If true, damage is ignored (still fires OnDamaged with 0 so AI can react to being hit) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health")
	bool bInvulnerable = false;

	/** Multiplier applied to all incoming damage */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Damage", meta=(ClampMin=0))
	float DamageMultiplier = 1.0f;

	/** Extra per-damage-type multipliers (e.g. weak to fire, resistant to bullets). Applied on top of DamageMultiplier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Damage")
	TMap<TSubclassOf<UDamageType>, float> DamageTypeMultipliers;

	/** Ignore damage coming from actors of the same class as the owner (e.g. monsters hitting each other) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Damage")
	bool bIgnoreDamageFromSameClass = true;

	/** If true, health slowly comes back after the owner has not been damaged for RegenDelay seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Regeneration")
	bool bRegenerate = false;

	/** Health regenerated per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Regeneration", meta=(ClampMin=0, EditCondition="bRegenerate"))
	float RegenPerSecond = 5.0f;

	/** Seconds without taking damage before regeneration starts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Regeneration", meta=(ClampMin=0, EditCondition="bRegenerate"))
	float RegenDelay = 10.0f;

	/** Regeneration stops at this fraction of MaxHealth (1 = full heal) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Health|Regeneration", meta=(ClampMin=0, ClampMax=1, EditCondition="bRegenerate"))
	float RegenMaxFraction = 1.0f;

	/** Turns regeneration on/off at runtime */
	UFUNCTION(BlueprintCallable, Category="Health|Regeneration")
	void SetRegenerationEnabled(bool bEnabled);

	// ---------- Events ----------

	/** Fired on every accepted hit (after multipliers), before health changes */
	UPROPERTY(BlueprintAssignable, Category="Health")
	FOnHealthDamaged OnDamaged;

	/** Fired whenever health value changes (damage, heal, regen) */
	UPROPERTY(BlueprintAssignable, Category="Health")
	FOnHealthChanged OnHealthChanged;

	/** Fired once when health reaches zero */
	UPROPERTY(BlueprintAssignable, Category="Health")
	FOnHealthDeath OnDeath;

	/** C++ listeners (loot, AI, beast death handling). Fired before OnDeath */
	FOnHealthDeathNative OnDeathNative;

	// ---------- API ----------

	/** Applies damage directly (bypasses the actor damage pipeline). Returns damage actually dealt */
	UFUNCTION(BlueprintCallable, Category="Health")
	float ApplyHealthDamage(float Amount, AController* InstigatedBy = nullptr, AActor* DamageCauser = nullptr, const UDamageType* DamageType = nullptr);

	/** Restores health. Returns amount actually healed */
	UFUNCTION(BlueprintCallable, Category="Health")
	float Heal(float Amount);

	/** Kills the owner instantly */
	UFUNCTION(BlueprintCallable, Category="Health")
	void Kill(AController* Killer = nullptr, AActor* DamageCauser = nullptr);

	/** Brings a dead owner back with the given fraction of MaxHealth */
	UFUNCTION(BlueprintCallable, Category="Health")
	void Revive(float HealthFraction = 1.0f);

	/** Changes max health, optionally scaling current health proportionally */
	UFUNCTION(BlueprintCallable, Category="Health")
	void SetMaxHealth(float NewMaxHealth, bool bScaleCurrentHealth = true);

	UFUNCTION(BlueprintPure, Category="Health")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category="Health")
	float GetHealthPercent() const { return MaxHealth > 0.0f ? Health / MaxHealth : 0.0f; }

	UFUNCTION(BlueprintPure, Category="Health")
	bool IsDead() const { return bDead; }

	/** World location of the last point hit (zero if last damage was not point damage) */
	UFUNCTION(BlueprintPure, Category="Health")
	FVector GetLastHitLocation() const { return LastHitLocation; }

	/** Direction the last hit travelled in (from attacker towards owner) */
	UFUNCTION(BlueprintPure, Category="Health")
	FVector GetLastHitDirection() const { return LastHitDirection; }

	/** Controller that last damaged the owner */
	UFUNCTION(BlueprintPure, Category="Health")
	AController* GetLastInstigator() const { return LastInstigator.Get(); }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION()
	void HandleTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	UFUNCTION()
	void HandleTakePointDamage(AActor* DamagedActor, float Damage, AController* InstigatedBy, FVector HitLocation, UPrimitiveComponent* HitComponent, FName BoneName, FVector ShotFromDirection, const UDamageType* DamageType, AActor* DamageCauser);

	float ComputeDamage(float RawDamage, const UDamageType* DamageType) const;
	void SetHealthInternal(float NewHealth);
	void UpdateRegenTick();
	void BroadcastDeath(AController* Killer, AActor* DamageCauser);

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Health")
	float Health = 0.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Health")
	bool bDead = false;

	FVector LastHitLocation = FVector::ZeroVector;
	FVector LastHitDirection = FVector::ZeroVector;
	TWeakObjectPtr<AController> LastInstigator;
	float LastDamageTime = -1000.0f;

	/** Set by HandleTakePointDamage, consumed by the following ApplyHealthDamage */
	bool bPendingPointHit = false;
	FVector PendingHitLocation = FVector::ZeroVector;
	FVector PendingHitDirection = FVector::ZeroVector;
};
