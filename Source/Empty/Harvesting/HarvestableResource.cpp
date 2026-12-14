// A world resource gathered with the right melee tool

#include "Harvesting/HarvestableResource.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/CollisionProfile.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "ShooterMeleeWeapon.h"
#include "Inventory/Components/InventoryComponent.h"
#include "Inventory/Data/InventoryTypes.h"
#include "Inventory/World/WorldItemActor.h"
#include "Empty.h"

AHarvestableResource::AHarvestableResource()
{
	PrimaryActorTick.bCanEverTick = false;

	// root at the base of the tree, so it sits on the ground when placed
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// visual only, the capsule does the collision (works with meshes that have no collision)
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	// trunk collision: blocks the player and gets hit by the melee sweep. Resize / move it to fit the trunk
	TrunkCollision = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Trunk Collision"));
	TrunkCollision->SetupAttachment(Root);
	TrunkCollision->InitCapsuleSize(35.0f, 250.0f);
	TrunkCollision->SetRelativeLocation(FVector(0.0f, 0.0f, 250.0f));
	TrunkCollision->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	TrunkCollision->SetCanEverAffectNavigation(true);

	OverflowWorldItemClass = AWorldItemActor::StaticClass();
}

void AHarvestableResource::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (!bFromFoliage)
	{
		ApplyCollisionMode();
	}
}

void AHarvestableResource::ApplyCollisionMode()
{
	if (bUseMeshCollision)
	{
		// the mesh blocks and gets hit, the capsule is not needed
		Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		TrunkCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	else
	{
		Mesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		TrunkCollision->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	}
}

void AHarvestableResource::InitFromFoliage(UStaticMesh* FoliageMesh, const UPrimitiveComponent* FoliageComponent)
{
	if (FoliageMesh)
	{
		Mesh->SetStaticMesh(FoliageMesh);
	}

	bUseMeshCollision = true;
	bFromFoliage = true;
	ApplyCollisionMode();

	// exactly the same collision settings the painted tree had
	if (FoliageComponent)
	{
		Mesh->SetCollisionEnabled(FoliageComponent->GetCollisionEnabled());
		Mesh->SetCollisionObjectType(FoliageComponent->GetCollisionObjectType());
		Mesh->SetCollisionResponseToChannels(FoliageComponent->GetCollisionResponseToChannels());
	}
}

void AHarvestableResource::BeginPlay()
{
	Super::BeginPlay();

	HitsRemaining = FMath::RandRange(FMath::Max(1, MinHits), FMath::Max(MinHits, MaxHits));
}

void AHarvestableResource::ReceiveMeleeHit_Implementation(AShooterWeapon* Weapon, const FHitResult& Hit, float Damage, FName ToolType)
{
	if (HitsRemaining <= 0)
	{
		return;
	}

	// only the right tool works
	const AShooterMeleeWeapon* Tool = Cast<AShooterMeleeWeapon>(Weapon);

	if (!Tool || !Tool->CanHarvest(RequiredHarvestTag))
	{
		BP_OnWrongTool(Hit);
		return;
	}

	--HitsRemaining;

	// resources straight into the inventory of whoever swung the tool
	const int32 Amount = FMath::RandRange(FMath::Max(0, MinAmountPerHit), FMath::Max(MinAmountPerHit, MaxAmountPerHit));
	GiveResource(Tool->GetOwner(), Amount, Hit.ImpactPoint + Hit.ImpactNormal * 40.0f);

	AddChopMark(Hit);

	BP_OnHarvested(Hit, Amount, HitsRemaining);

	if (HitsRemaining <= 0)
	{
		OnDepleted();
	}
}

void AHarvestableResource::GiveResource(AActor* Harvester, int32 Amount, const FVector& DropLocation)
{
	if (!ResourceItem || Amount <= 0)
	{
		if (!ResourceItem)
		{
			UE_LOG(LogEmpty, Warning, TEXT("%s: Resource Item is not set, nothing to give."), *GetName());
		}

		return;
	}

	FInventoryItem Item = FInventoryItem::MakeFromDefinition(ResourceItem, Amount);

	if (UInventoryComponent* Inventory = Harvester ? Harvester->FindComponentByClass<UInventoryComponent>() : nullptr)
	{
		const FInventoryAddResult Result = Inventory->TryAddItem(Item);
		Item.Quantity = Result.RemainderQuantity;
	}

	// inventory full (or no inventory): drop the rest on the ground
	if (Item.Quantity > 0)
	{
		AWorldItemActor::SpawnWorldItem(this, OverflowWorldItemClass, Item, FTransform(DropLocation));
	}
}

void AHarvestableResource::AddChopMark(const FHitResult& Hit)
{
	if (!ChopMarkMaterial)
	{
		return;
	}

	// decal faces into the surface, randomly rolled a bit so marks don't look identical
	FRotator DecalRotation = (-Hit.ImpactNormal).Rotation();
	DecalRotation.Roll = FMath::FRandRange(-20.0f, 20.0f);

	UGameplayStatics::SpawnDecalAttached(ChopMarkMaterial, ChopMarkSize, Mesh, NAME_None,
		Hit.ImpactPoint, DecalRotation, EAttachLocation::KeepWorldPosition, 0.0f);
}

void AHarvestableResource::OnDepleted()
{
	BP_OnDepleted();

	// for now just disappear. A falling animation can be added later in BP_OnDepleted
	Destroy();
}
