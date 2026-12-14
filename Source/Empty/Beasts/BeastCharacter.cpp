// Base class for all animals and monsters

#include "Beasts/BeastCharacter.h"
#include "Beasts/AI/BeastAIController.h"
#include "Combat/HealthComponent.h"
#include "Loot/LootDropComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"
#include "EngineUtils.h"

namespace BeastPrivate
{
	static const FName PlaceholderColorParam(TEXT("Color"));
}

ABeastCharacter::ABeastCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;

	// placeholder box, sized to the capsule in OnConstruction
	PlaceholderMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderMesh"));
	PlaceholderMesh->SetupAttachment(GetCapsuleComponent());
	PlaceholderMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	PlaceholderMesh->SetCanEverAffectNavigation(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	if (CubeMesh.Succeeded())
	{
		PlaceholderMesh->SetStaticMesh(CubeMesh.Object);
	}

	if (ShapeMaterial.Succeeded())
	{
		PlaceholderMesh->SetMaterial(0, ShapeMaterial.Object);
	}

	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));
	LootDrop = CreateDefaultSubobject<ULootDropComponent>(TEXT("LootDrop"));

	// face where we walk, AI does not rotate the body directly
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, TurnRate, 0.0f);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = ABeastAIController::StaticClass();
}

void ABeastCharacter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	RefreshPlaceholder();
}

void ABeastCharacter::BeginPlay()
{
	Super::BeginPlay();

	RefreshPlaceholder();

	HomeLocation = GetActorLocation();
	HomeRotation = GetActorRotation();

	GetCharacterMovement()->RotationRate = FRotator(0.0f, TurnRate, 0.0f);
	SetRunning(false);

	// a Blueprint that had its own "Health" component before reparenting can lose the C++ one
	if (!Health)
	{
		Health = FindComponentByClass<UHealthComponent>();
	}

	if (!Health)
	{
		UE_LOG(LogTemp, Error, TEXT("%s: no Health component! Recreate the Blueprint from BeastCharacter."), *GetName());
		return;
	}

	Health->OnDamaged.AddDynamic(this, &ABeastCharacter::HandleDamaged);
	Health->OnDeathNative.AddUObject(this, &ABeastCharacter::HandleDeath);
}

// ---------------------------------------------------------------------------
// Placeholder
// ---------------------------------------------------------------------------

bool ABeastCharacter::HasRealMesh() const
{
	return GetMesh() && GetMesh()->GetSkeletalMeshAsset() != nullptr;
}

bool ABeastCharacter::UsesAnimBlueprint() const
{
	return GetMesh()
		&& GetMesh()->GetAnimationMode() == EAnimationMode::AnimationBlueprint
		&& GetMesh()->GetAnimInstance() != nullptr;
}

void ABeastCharacter::RefreshPlaceholder()
{
	const bool bShowPlaceholder = !HasRealMesh();
	PlaceholderMesh->SetVisibility(bShowPlaceholder);
	PlaceholderMesh->SetHiddenInGame(!bShowPlaceholder);

	if (!bShowPlaceholder)
	{
		return;
	}

	// fill the capsule (engine cube is 100 cm)
	const float Radius = GetCapsuleComponent()->GetUnscaledCapsuleRadius();
	const float HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	PlaceholderMesh->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector::ZeroVector,
		FVector(Radius * 2.0f / 100.0f, Radius * 1.6f / 100.0f, HalfHeight * 2.0f / 100.0f)));

	if (!PlaceholderMID)
	{
		PlaceholderMID = PlaceholderMesh->CreateDynamicMaterialInstance(0);
	}

	if (PlaceholderMID)
	{
		PlaceholderMID->SetVectorParameterValue(BeastPrivate::PlaceholderColorParam, PlaceholderColor);
	}
}

// ---------------------------------------------------------------------------
// Movement
// ---------------------------------------------------------------------------

void ABeastCharacter::SetRunning(bool bRun)
{
	bRunning = bRun;
	GetCharacterMovement()->MaxWalkSpeed = bRun ? RunSpeed : WalkSpeed;
}

ABeastCharacter* ABeastCharacter::GetValidHerdLeader() const
{
	ABeastCharacter* Leader = HerdLeader.Get();
	return IsValid(Leader) && Leader != this && !Leader->IsDead() ? Leader : nullptr;
}

ABeastCharacter* ABeastCharacter::ElectNewHerdLeader(ABeastCharacter* OldLeader)
{
	if (!OldLeader || !OldLeader->GetWorld())
	{
		return nullptr;
	}

	// everyone who followed the old leader
	TArray<ABeastCharacter*> Followers;
	for (TActorIterator<ABeastCharacter> It(OldLeader->GetWorld()); It; ++It)
	{
		if (*It != OldLeader && It->HerdLeader == OldLeader && !It->IsDead())
		{
			Followers.Add(*It);
		}
	}

	if (Followers.IsEmpty())
	{
		return nullptr;
	}

	// the first follower takes over and starts its own idle movement (patrol route etc.)
	ABeastCharacter* NewLeader = Followers[0];
	NewLeader->HerdLeader = nullptr;

	for (int32 Index = 1; Index < Followers.Num(); ++Index)
	{
		Followers[Index]->HerdLeader = NewLeader;
	}

	if (ABeastAIController* LeaderAI = Cast<ABeastAIController>(NewLeader->GetController()))
	{
		LeaderAI->ReturnToIdle();
	}

	return NewLeader;
}

void ABeastCharacter::NotifyTargetSpotted(AActor* Target)
{
	BP_OnTargetSpotted(Target);
}

void ABeastCharacter::NotifyTargetLost(AActor* Target)
{
	BP_OnTargetLost(Target);
}

void ABeastCharacter::NotifyAttackHit(AActor* Victim)
{
	BP_OnAttackHit(Victim);
}

void ABeastCharacter::StopBeastOneShot()
{
	if (UsesAnimBlueprint())
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->StopAllMontages(0.2f);
		}
		return;
	}

	GetWorldTimerManager().ClearTimer(SimpleOneShotTimer);
	OnSimpleOneShotFinished();
}

// ---------------------------------------------------------------------------
// Animation
// ---------------------------------------------------------------------------

UAnimSequenceBase* ABeastCharacter::GetAnimForSlot(EBeastAnimSlot Slot) const
{
	switch (Slot)
	{
	case EBeastAnimSlot::Attack:
		{
			TArray<UAnimSequenceBase*> Valid;
			for (UAnimSequenceBase* Anim : Animations.Attacks)
			{
				if (Anim)
				{
					Valid.Add(Anim);
				}
			}
			return Valid.Num() > 0 ? Valid[FMath::RandHelper(Valid.Num())] : nullptr;
		}
	case EBeastAnimSlot::HitReact: return Animations.HitReact;
	case EBeastAnimSlot::Death:    return Animations.Death;
	case EBeastAnimSlot::Notice:   return Animations.Notice;
	}

	return nullptr;
}

float ABeastCharacter::PlayBeastAnimation(EBeastAnimSlot Slot, float PlayRate)
{
	UAnimSequenceBase* Anim = GetAnimForSlot(Slot);
	if (!Anim || !HasRealMesh())
	{
		return 0.0f;
	}

	PlayRate = FMath::Max(0.01f, PlayRate);
	const float Duration = Anim->GetPlayLength() / PlayRate;
	const bool bHoldPose = Slot == EBeastAnimSlot::Death;

	// AnimBP mode: play in the one-shot slot on top of the AnimBP locomotion
	if (UsesAnimBlueprint())
	{
		UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
		UAnimMontage* Montage = Cast<UAnimMontage>(Anim);

		if (Montage)
		{
			AnimInstance->Montage_Play(Montage, PlayRate);
		}
		else
		{
			Montage = AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, OneShotSlotName, 0.1f, 0.15f, PlayRate);
		}

		// death: freeze on the last frame instead of blending back to idle
		if (bHoldPose && Montage)
		{
			TWeakObjectPtr<UAnimMontage> WeakMontage = Montage;
			FTimerHandle PauseTimer;
			GetWorldTimerManager().SetTimer(PauseTimer, FTimerDelegate::CreateWeakLambda(this, [this, WeakMontage]()
			{
				if (UAnimInstance* Instance = GetMesh()->GetAnimInstance())
				{
					Instance->Montage_Pause(WeakMontage.Get());
				}
			}), FMath::Max(0.01f, Duration - 0.05f), false);
		}

		return Duration;
	}

	// simple mode: play the sequence directly on the mesh
	GetMesh()->PlayAnimation(Anim, false);
	GetMesh()->SetPlayRate(PlayRate);
	CurrentLoopAnim = nullptr;
	bSimpleOneShotPlaying = true;
	bHoldLastFrame = bHoldPose;

	GetWorldTimerManager().ClearTimer(SimpleOneShotTimer);
	if (!bHoldPose)
	{
		GetWorldTimerManager().SetTimer(SimpleOneShotTimer, this, &ABeastCharacter::OnSimpleOneShotFinished, Duration, false);
	}

	return Duration;
}

void ABeastCharacter::OnSimpleOneShotFinished()
{
	bSimpleOneShotPlaying = false;
	CurrentLoopAnim = nullptr; // force the locomotion loop to restart
}

void ABeastCharacter::UpdateSimpleLocomotion()
{
	if (bSimpleOneShotPlaying)
	{
		return;
	}

	const float Speed = GetVelocity().Size2D();

	UAnimSequenceBase* Anim = Animations.Idle;
	float Rate = 1.0f;

	if (Speed > 10.0f)
	{
		const bool bRunAnim = Speed > (WalkSpeed + RunSpeed) * 0.5f;

		if (bRunAnim && Animations.Run)
		{
			Anim = Animations.Run;
			Rate = Speed / Animations.RunAnimSpeed;
		}
		else if (Animations.Walk)
		{
			// no run animation: walk played faster
			Anim = Animations.Walk;
			Rate = Speed / Animations.WalkAnimSpeed;
		}

		Rate = FMath::Clamp(Rate, 0.5f, 2.5f);
	}

	if (!Anim)
	{
		Anim = Animations.Idle ? Animations.Idle : Animations.Walk;
		Rate = 1.0f;
	}

	if (Anim)
	{
		PlaySimpleLoop(Anim, Rate);
	}
}

void ABeastCharacter::PlaySimpleLoop(UAnimSequenceBase* Anim, float PlayRate)
{
	if (Anim != CurrentLoopAnim)
	{
		GetMesh()->PlayAnimation(Anim, true);
		CurrentLoopAnim = Anim;
	}

	GetMesh()->SetPlayRate(PlayRate);
}

// ---------------------------------------------------------------------------
// Tick
// ---------------------------------------------------------------------------

void ABeastCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bDead && HasRealMesh() && !UsesAnimBlueprint())
	{
		UpdateSimpleLocomotion();
	}
}

// ---------------------------------------------------------------------------
// Damage
// ---------------------------------------------------------------------------

void ABeastCharacter::HandleDamaged(UHealthComponent* HealthComponent, float DamageAmount, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	if (bDead)
	{
		return;
	}

	OnHit(DamageAmount, InstigatedBy, DamageCauser);
	BP_OnHit(DamageAmount, Health ? Health->GetLastHitDirection() : FVector::ZeroVector, InstigatedBy);
}

void ABeastCharacter::OnHit(float DamageAmount, AController* InstigatedBy, AActor* DamageCauser)
{
	if (DamageAmount <= 0.0f)
	{
		return;
	}

	FlashHit();

	// let the AI react (flee, fight back...)
	if (ABeastAIController* BeastAI = Cast<ABeastAIController>(GetController()))
	{
		AActor* Attacker = InstigatedBy && InstigatedBy->GetPawn() ? InstigatedBy->GetPawn() : DamageCauser;
		BeastAI->HandleBeastDamaged(Attacker);
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastHitReactTime < HitReactCooldown)
	{
		return;
	}

	LastHitReactTime = Now;

	PlayBeastAnimation(EBeastAnimSlot::HitReact);
}

void ABeastCharacter::FlashHit()
{
	if (PlaceholderMID)
	{
		PlaceholderMID->SetVectorParameterValue(BeastPrivate::PlaceholderColorParam, HitFlashColor);
	}

	if (HitFlashOverlayMaterial && HasRealMesh())
	{
		GetMesh()->SetOverlayMaterial(HitFlashOverlayMaterial);
	}

	GetWorldTimerManager().SetTimer(HitFlashTimer, this, &ABeastCharacter::EndHitFlash, FMath::Max(0.01f, HitFlashDuration), false);
}

void ABeastCharacter::EndHitFlash()
{
	if (PlaceholderMID)
	{
		PlaceholderMID->SetVectorParameterValue(BeastPrivate::PlaceholderColorParam, PlaceholderColor);
	}

	if (HitFlashOverlayMaterial && HasRealMesh())
	{
		GetMesh()->SetOverlayMaterial(nullptr);
	}
}

// ---------------------------------------------------------------------------
// Death
// ---------------------------------------------------------------------------

void ABeastCharacter::Kill(AController* Killer)
{
	if (Health)
	{
		Health->Kill(Killer, nullptr);
	}
}

void ABeastCharacter::HandleDeath(UHealthComponent* HealthComponent, AController* Killer, AActor* DamageCauser)
{
	if (bDead)
	{
		return;
	}

	bDead = true;
	OnDeath(Killer, DamageCauser);
}

void ABeastCharacter::OnDeath(AController* Killer, AActor* DamageCauser)
{
	// stop moving and thinking
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	DetachFromControllerPendingDestroy();

	// dying body does not block the player or stop bullets
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	GetWorldTimerManager().ClearTimer(SimpleOneShotTimer);
	bSimpleOneShotPlaying = false;

	// a dead leader hands the herd over to one of its followers
	ElectNewHerdLeader(this);
	HerdLeader = nullptr;

	OnBeastDied.Broadcast(this, Killer);
	BP_OnDeath(Killer);

	// play the death animation and disappear when it ends, or disappear right away
	const float DeathAnimTime = PlayBeastAnimation(EBeastAnimSlot::Death);

	if (DeathAnimTime > 0.0f)
	{
		GetWorldTimerManager().SetTimer(CorpseTimer, this, &ABeastCharacter::RemoveCorpse, DeathAnimTime, false);
	}
	else
	{
		RemoveCorpse();
	}
}

void ABeastCharacter::RemoveCorpse()
{
	// hide now, destroy next frame (lets loot and other death listeners finish safely)
	SetActorHiddenInGame(true);
	SetLifeSpan(0.1f);
}
