#include "Crafting/CraftingStation.h"
#include "Crafting/CraftingLibrary.h"
#include "Crafting/CraftingRecipe.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Inventory/Components/InventoryComponent.h"
#include "Inventory/Data/ItemDefinition.h"
#include "Inventory/World/WorldItemActor.h"
#include "UObject/ConstructorHelpers.h"
#include "GameFramework/Pawn.h"
#include "Variant_Shooter/ShooterPlayerController.h"

#define LOCTEXT_NAMESPACE "CraftingStation"

ACraftingStation::ACraftingStation()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		InactiveMesh = CubeMesh.Object;
		MeshComponent->SetStaticMesh(CubeMesh.Object);
	}

	StationName = LOCTEXT("StationName", "Crafting Station");
	NeedsBatteryPrompt = LOCTEXT("NeedsBattery", "Needs a battery");
	InsertBatteryPrompt = LOCTEXT("InsertBattery", "Insert battery");
	UsePrompt = LOCTEXT("Use", "Use Crafting Station");
}

void ACraftingStation::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	bActivated = bStartActivated;
	ApplyStateMesh();
}

void ACraftingStation::BeginPlay()
{
	Super::BeginPlay();

	ApplyStateMesh();
}

void ACraftingStation::SetActivated(bool bNewActivated, AActor* Interactor)
{
	if (bActivated == bNewActivated)
	{
		return;
	}

	bActivated = bNewActivated;
	ApplyStateMesh();

	if (bActivated)
	{
		OnActivated.Broadcast(Interactor);
		BP_OnActivated(Interactor);
	}
}

bool ACraftingStation::HasBattery(const AActor* Interactor) const
{
	return BatteryItem && UCraftingLibrary::GetOwnedQuantity(GetInventoryOf(Interactor), BatteryItem) > 0;
}

TArray<UCraftingRecipe*> ACraftingStation::GetRecipes() const
{
	TArray<UCraftingRecipe*> Result;
	for (UCraftingRecipe* Recipe : Recipes)
	{
		if (Recipe && Recipe->IsRecipeValid())
		{
			Result.Add(Recipe);
		}
	}
	return Result;
}

FText ACraftingStation::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	if (bActivated)
	{
		return UsePrompt;
	}

	return HasBattery(Interactor) ? InsertBatteryPrompt : NeedsBatteryPrompt;
}

bool ACraftingStation::CanInteract_Implementation(AActor* Interactor) const
{
	if (!Interactor)
	{
		return false;
	}

	return bActivated || HasBattery(Interactor);
}

void ACraftingStation::Interact_Implementation(AActor* Interactor)
{
	if (!Interactor)
	{
		return;
	}

	if (!bActivated)
	{
		if (UCraftingLibrary::RemoveItem(GetInventoryOf(Interactor), BatteryItem, 1) > 0)
		{
			SetActivated(true, Interactor);
		}
		return;
	}

	OnStationUsed.Broadcast(Interactor);
	BP_OnStationUsed(Interactor);

	if (const APawn* Pawn = Cast<APawn>(Interactor))
	{
		if (AShooterPlayerController* PlayerController = Cast<AShooterPlayerController>(Pawn->GetController()))
		{
			PlayerController->OpenCraftingStation(this);
		}
	}
}

UInventoryComponent* ACraftingStation::GetInventoryOf(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UInventoryComponent>() : nullptr;
}

void ACraftingStation::ApplyStateMesh()
{
	if (!MeshComponent)
	{
		return;
	}

	UStaticMesh* TargetMesh = (bActivated && ActiveMesh) ? ActiveMesh.Get() : InactiveMesh.Get();
	if (TargetMesh && MeshComponent->GetStaticMesh() != TargetMesh)
	{
		MeshComponent->SetStaticMesh(TargetMesh);
	}
}

#undef LOCTEXT_NAMESPACE
