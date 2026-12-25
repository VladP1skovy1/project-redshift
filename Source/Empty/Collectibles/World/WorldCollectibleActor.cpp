#include "Collectibles/World/WorldCollectibleActor.h"
#include "Collectibles/Components/CollectiblesComponent.h"
#include "Collectibles/Data/CollectibleDefinition.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "EmptyPlayerController.h"
#include "Empty.h"

AWorldCollectibleActor::AWorldCollectibleActor()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);

	MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	MeshComponent->SetCollisionResponseToAllChannels(ECR_Block);
	MeshComponent->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	MeshComponent->SetGenerateOverlapEvents(false);
}

void AWorldCollectibleActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshVisuals();
}

void AWorldCollectibleActor::BeginPlay()
{
	Super::BeginPlay();
	RefreshVisuals();
}

void AWorldCollectibleActor::InitializeCollectible(const UCollectibleDefinition* InDefinition)
{
	CollectibleDefinition = InDefinition;
	RefreshVisuals();
}

void AWorldCollectibleActor::RefreshVisuals()
{
	if (!bOverrideWorldMesh && CollectibleDefinition && CollectibleDefinition->WorldMesh)
	{
		MeshComponent->SetStaticMesh(CollectibleDefinition->WorldMesh);
	}
}

FText AWorldCollectibleActor::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	if (!CollectibleDefinition)
	{
		return FText::GetEmpty();
	}

	const FText Title = CollectibleDefinition->GetEffectiveDisplayName();

	if (!bDestroyOnCollect)
	{
		return FText::Format(
			NSLOCTEXT("Collectibles", "PromptExamine", "Examine {0}"),
			Title);
	}

	return FText::Format(
		NSLOCTEXT("Collectibles", "PromptCollect", "Collect {0}"),
		Title);
}

bool AWorldCollectibleActor::CanInteract_Implementation(AActor* Interactor) const
{
	if (!CollectibleDefinition || !Interactor)
	{
		return false;
	}

	return Interactor->FindComponentByClass<UCollectiblesComponent>() != nullptr;
}

void AWorldCollectibleActor::Interact_Implementation(AActor* Interactor)
{
	if (!CollectibleDefinition || !Interactor)
	{
		return;
	}

	UCollectiblesComponent* CollectiblesComp = Interactor->FindComponentByClass<UCollectiblesComponent>();
	if (!CollectiblesComp)
	{
		return;
	}

	const bool bNewlyCollected = CollectiblesComp->TryCollect(CollectibleDefinition);

	UE_LOG(LogEmpty, Log, TEXT("Interacted with collectible '%s' (newly collected: %s)."),
		*CollectibleDefinition->GetEffectiveDisplayName().ToString(),
		bNewlyCollected ? TEXT("true") : TEXT("false"));

	OnCollected.Broadcast(Interactor, CollectibleDefinition);

	// Open the menu if explicitly requested, or when re-examining a permanent world object already collected.
	const bool bShouldOpenMenu = bOpenMenuOnCollect || (!bDestroyOnCollect && !bNewlyCollected);
	if (bShouldOpenMenu)
	{
		if (const APawn* InteractorPawn = Cast<APawn>(Interactor))
		{
			if (AEmptyPlayerController* PlayerController = Cast<AEmptyPlayerController>(InteractorPawn->GetController()))
			{
				PlayerController->OpenCollectiblesMenu(CollectibleDefinition);
			}
		}
	}

	if (bDestroyOnCollect)
	{
		Destroy();
	}
}
