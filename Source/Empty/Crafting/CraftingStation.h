#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/InteractableInterface.h"
#include "CraftingStation.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class UItemDefinition;
class UCraftingRecipe;
class UInventoryComponent;
class AWorldItemActor;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCraftingStationEvent, AActor*, Interactor);

UCLASS(Blueprintable)
class EMPTY_API ACraftingStation : public AActor, public IInteractableInterface
{
	GENERATED_BODY()

public:

	ACraftingStation();

	UPROPERTY(BlueprintAssignable, Category = "Crafting Station|Events")
	FOnCraftingStationEvent OnActivated;

	UPROPERTY(BlueprintAssignable, Category = "Crafting Station|Events")
	FOnCraftingStationEvent OnStationUsed;

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting Station")
	TObjectPtr<const UItemDefinition> BatteryItem;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting Station")
	TObjectPtr<UStaticMesh> InactiveMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting Station")
	TObjectPtr<UStaticMesh> ActiveMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting Station")
	TArray<TObjectPtr<UCraftingRecipe>> Recipes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting Station")
	TSubclassOf<AWorldItemActor> DropActorClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting Station")
	bool bStartActivated = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting Station|Text")
	FText StationName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting Station|Text")
	FText NeedsBatteryPrompt;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting Station|Text")
	FText InsertBatteryPrompt;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting Station|Text")
	FText UsePrompt;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, SaveGame, Category = "Crafting Station")
	bool bActivated = false;

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Crafting Station", meta = (DisplayName = "On Activated"))
	void BP_OnActivated(AActor* Interactor);

	UFUNCTION(BlueprintImplementableEvent, Category = "Crafting Station", meta = (DisplayName = "On Station Used"))
	void BP_OnStationUsed(AActor* Interactor);

public:

	UFUNCTION(BlueprintPure, Category = "Crafting Station")
	bool IsActivated() const { return bActivated; }

	UFUNCTION(BlueprintCallable, Category = "Crafting Station")
	void SetActivated(bool bNewActivated, AActor* Interactor = nullptr);

	UFUNCTION(BlueprintPure, Category = "Crafting Station")
	bool HasBattery(const AActor* Interactor) const;

	UFUNCTION(BlueprintPure, Category = "Crafting Station")
	TArray<UCraftingRecipe*> GetRecipes() const;

	UFUNCTION(BlueprintPure, Category = "Crafting Station")
	TSubclassOf<AWorldItemActor> GetDropActorClass() const { return DropActorClass; }

	UFUNCTION(BlueprintPure, Category = "Crafting Station")
	const FText& GetStationName() const { return StationName; }

	virtual FText GetInteractionPrompt_Implementation(AActor* Interactor) const override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual void Interact_Implementation(AActor* Interactor) override;

private:

	static UInventoryComponent* GetInventoryOf(const AActor* Actor);
	void ApplyStateMesh();
};
