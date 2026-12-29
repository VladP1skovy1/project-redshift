#include "Travel/LevelPortalActor.h"
#include "Components/StaticMeshComponent.h"
#include "Empty.h"
#include "Kismet/GameplayStatics.h"
#include "Session/PlayerSessionStateSubsystem.h"

ALevelPortalActor::ALevelPortalActor()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);

	// Match AWorldCollectibleActor collision so look-trace interaction hits reliably without pushing the camera.
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Block);
	MeshComponent->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	MeshComponent->SetGenerateOverlapEvents(false);

	InteractionPrompt = NSLOCTEXT("Travel", "DefaultPortalPrompt", "Enter Portal");
}

FText ALevelPortalActor::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	if (!CanInteract_Implementation(Interactor))
	{
		return FText::GetEmpty();
	}

	return InteractionPrompt;
}

bool ALevelPortalActor::CanInteract_Implementation(AActor* Interactor) const
{
	return bIsPortalEnabled && !bHasTriggeredTravel && !TargetLevel.IsNull() && Interactor != nullptr;
}

void ALevelPortalActor::Interact_Implementation(AActor* Interactor)
{
	if (!CanInteract_Implementation(Interactor))
	{
		return;
	}

	bHasTriggeredTravel = true;
	OnPortalActivated.Broadcast(Interactor, TargetLevel);

	if (UPlayerSessionStateSubsystem* SessionSubsystem = UPlayerSessionStateSubsystem::Get(this))
	{
		FLevelTravelSpawnOverride SpawnOverride;
		SpawnOverride.bUseCustomLocation = bUseCustomSpawnLocation;
		SpawnOverride.CustomLocation = TargetSpawnLocation;
		SpawnOverride.bOverrideRotation = bOverrideSpawnRotation;
		SpawnOverride.CustomRotation = TargetSpawnRotation;
		SpawnOverride.PlayerStartTag = TargetPlayerStartTag;

		if (!SessionSubsystem->TravelToLevel(TargetLevel, Interactor, bSavePlayerStateBeforeTravel, SpawnOverride))
		{
			bHasTriggeredTravel = false;
		}
		return;
	}

	UE_LOG(LogEmpty, Warning, TEXT("ALevelPortalActor::Interact - UPlayerSessionStateSubsystem unavailable; opening level directly without session save."));
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, TargetLevel, true);
}
