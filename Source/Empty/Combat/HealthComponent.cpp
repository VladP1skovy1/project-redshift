// Health component: tracks hit points for any actor (beasts, breakable props, etc.)

#include "Combat/HealthComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"
#include "Engine/World.h"

UHealthComponent::UHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	Health = FMath::Clamp(MaxHealth * StartHealthFraction, 0.0f, MaxHealth);
	bDead = Health <= 0.0f;

	if (AActor* Owner = GetOwner())
	{
		Owner->OnTakePointDamage.AddDynamic(this, &UHealthComponent::HandleTakePointDamage);
		Owner->OnTakeAnyDamage.AddDynamic(this, &UHealthComponent::HandleTakeAnyDamage);
	}

	UpdateRegenTick();
}

void UHealthComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AActor* Owner = GetOwner())
	{
		Owner->OnTakePointDamage.RemoveDynamic(this, &UHealthComponent::HandleTakePointDamage);
		Owner->OnTakeAnyDamage.RemoveDynamic(this, &UHealthComponent::HandleTakeAnyDamage);
	}

	Super::EndPlay(EndPlayReason);
}

void UHealthComponent::HandleTakePointDamage(AActor* DamagedActor, float Damage, AController* InstigatedBy, FVector HitLocation, UPrimitiveComponent* HitComponent, FName BoneName, FVector ShotFromDirection, const UDamageType* DamageType, AActor* DamageCauser)
{
	// point damage is broadcast before "any damage", so just remember where we were hit
	bPendingPointHit = true;
	PendingHitLocation = HitLocation;
	PendingHitDirection = ShotFromDirection.GetSafeNormal();
}

void UHealthComponent::HandleTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	ApplyHealthDamage(Damage, InstigatedBy, DamageCauser, DamageType);
}

float UHealthComponent::ComputeDamage(float RawDamage, const UDamageType* DamageType) const
{
	float Result = RawDamage * DamageMultiplier;

	if (DamageType)
	{
		for (const TPair<TSubclassOf<UDamageType>, float>& Pair : DamageTypeMultipliers)
		{
			if (Pair.Key && DamageType->IsA(Pair.Key))
			{
				Result *= Pair.Value;
			}
		}
	}

	return FMath::Max(0.0f, Result);
}

float UHealthComponent::ApplyHealthDamage(float Amount, AController* InstigatedBy, AActor* DamageCauser, const UDamageType* DamageType)
{
	// point hit info is only valid for the hit it came with
	const bool bHadPointHit = bPendingPointHit;
	bPendingPointHit = false;

	if (bDead || Amount <= 0.0f)
	{
		return 0.0f;
	}

	AActor* Owner = GetOwner();

	if (bIgnoreDamageFromSameClass && Owner)
	{
		const AActor* Attacker = InstigatedBy ? InstigatedBy->GetPawn() : DamageCauser;
		if (Attacker && Attacker != Owner && Attacker->GetClass() == Owner->GetClass())
		{
			return 0.0f;
		}
	}

	const float FinalDamage = bInvulnerable ? 0.0f : ComputeDamage(Amount, DamageType);

	LastInstigator = InstigatedBy;
	LastDamageTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;

	// remember where the hit came from; without point damage derive it from the attacker position
	if (bHadPointHit)
	{
		LastHitLocation = PendingHitLocation;
		LastHitDirection = PendingHitDirection;
	}
	else if (Owner)
	{
		const AActor* Source = InstigatedBy && InstigatedBy->GetPawn() ? InstigatedBy->GetPawn() : DamageCauser;
		LastHitLocation = Owner->GetActorLocation();
		LastHitDirection = Source ? (Owner->GetActorLocation() - Source->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	}

	// always notify, even for 0 damage: AI wants to know it was attacked
	OnDamaged.Broadcast(this, FinalDamage, DamageType, InstigatedBy, DamageCauser);

	if (FinalDamage > 0.0f)
	{
		SetHealthInternal(Health - FinalDamage);

		if (Health <= 0.0f && !bDead)
		{
			bDead = true;
			UpdateRegenTick();
			BroadcastDeath(InstigatedBy, DamageCauser);
		}
	}

	return FinalDamage;
}

float UHealthComponent::Heal(float Amount)
{
	if (bDead || Amount <= 0.0f)
	{
		return 0.0f;
	}

	const float OldHealth = Health;
	SetHealthInternal(Health + Amount);
	return Health - OldHealth;
}

void UHealthComponent::Kill(AController* Killer, AActor* DamageCauser)
{
	if (bDead)
	{
		return;
	}

	SetHealthInternal(0.0f);
	bDead = true;
	UpdateRegenTick();
	BroadcastDeath(Killer, DamageCauser);
}

void UHealthComponent::Revive(float HealthFraction)
{
	bDead = false;
	SetHealthInternal(FMath::Max(1.0f, MaxHealth * FMath::Clamp(HealthFraction, 0.0f, 1.0f)));
	UpdateRegenTick();
}

void UHealthComponent::SetMaxHealth(float NewMaxHealth, bool bScaleCurrentHealth)
{
	NewMaxHealth = FMath::Max(1.0f, NewMaxHealth);
	const float Fraction = GetHealthPercent();
	MaxHealth = NewMaxHealth;

	SetHealthInternal(bScaleCurrentHealth ? MaxHealth * Fraction : FMath::Min(Health, MaxHealth));
}

void UHealthComponent::SetHealthInternal(float NewHealth)
{
	const float OldHealth = Health;
	Health = FMath::Clamp(NewHealth, 0.0f, MaxHealth);

	if (!FMath::IsNearlyEqual(OldHealth, Health))
	{
		OnHealthChanged.Broadcast(this, Health, Health - OldHealth);
	}

	UpdateRegenTick();
}

void UHealthComponent::SetRegenerationEnabled(bool bEnabled)
{
	bRegenerate = bEnabled;
	UpdateRegenTick();
}

void UHealthComponent::UpdateRegenTick()
{
	const bool bNeedsRegen = bRegenerate && !bDead && RegenPerSecond > 0.0f && Health < MaxHealth * RegenMaxFraction;
	SetComponentTickEnabled(bNeedsRegen);
}

void UHealthComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (GetWorld()->GetTimeSeconds() - LastDamageTime >= RegenDelay)
	{
		const float RegenCap = MaxHealth * RegenMaxFraction;
		SetHealthInternal(FMath::Min(Health + RegenPerSecond * DeltaTime, FMath::Max(Health, RegenCap)));
	}
}

void UHealthComponent::BroadcastDeath(AController* Killer, AActor* DamageCauser)
{
	// native listeners first: a Blueprint OnDeath handler may destroy the actor,
	// and destroyed components no longer receive dynamic delegate calls
	OnDeathNative.Broadcast(this, Killer, DamageCauser);
	OnDeath.Broadcast(this, Killer, DamageCauser);
}
