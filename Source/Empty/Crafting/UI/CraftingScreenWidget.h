#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CraftingScreenWidget.generated.h"

class UScrollBox;
class UTextBlock;
class UInventoryGridWidget;
class UInventoryComponent;
class UCraftingRecipe;
class UCraftingRecipeRowWidget;
class UCraftingRecipeScreenWidget;
class UWidget;
class ACraftingStation;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCraftingScreenCloseRequested);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCraftingRecipeChosen, UCraftingRecipe*, Recipe);

UCLASS(Abstract)
class EMPTY_API UCraftingScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	UCraftingScreenWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(BlueprintAssignable, Category = "Crafting|Events")
	FOnCraftingScreenCloseRequested OnCloseRequested;

	UPROPERTY(BlueprintAssignable, Category = "Crafting|Events")
	FOnCraftingRecipeChosen OnRecipeChosen;

protected:

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidget))
	TObjectPtr<UScrollBox> RecipeList;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidget))
	TObjectPtr<UInventoryGridWidget> PlayerInventoryGrid;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidget))
	TObjectPtr<UCraftingRecipeScreenWidget> RecipeScreen;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|UI")
	TSubclassOf<UCraftingRecipeRowWidget> RecipeRowClass;

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Crafting|UI", meta = (DisplayName = "On Recipe Chosen"))
	void BP_OnRecipeChosen(const UCraftingRecipe* Recipe);

public:

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void OpenForStation(ACraftingStation* InStation, UInventoryComponent* InInventory);

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void CloseScreen();

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void RefreshRows();

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void SetHighlightedIndex(int32 NewIndex, bool bScrollIntoView);

	UFUNCTION(BlueprintPure, Category = "Crafting|UI")
	int32 GetHighlightedIndex() const { return HighlightedIndex; }

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void OpenRecipe(UCraftingRecipe* Recipe);

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void ReturnToList();

	UFUNCTION(BlueprintPure, Category = "Crafting|UI")
	bool IsRecipeOpen() const { return bRecipeOpen; }

	UFUNCTION(BlueprintPure, Category = "Crafting|UI")
	ACraftingStation* GetStation() const { return Station.Get(); }

	UFUNCTION(BlueprintPure, Category = "Crafting|UI")
	UInventoryComponent* GetInventory() const { return Inventory.Get(); }

private:

	void BuildRows();
	void ClearRows();
	void ChooseRow(int32 RowIndex);
	void DropFromSlot(UInventoryComponent* SourceInventory, int32 SlotIndex, int32 Quantity);
	void SetRecipeVisible(bool bVisible);
	void HandleRecipeFinished();

	void HandleRowHovered(int32 RowIndex);
	void HandleRowClicked(int32 RowIndex);
	void HandleSlotHoverChanged(UInventoryComponent* InInventory, int32 SlotIndex, bool bIsHovered);

	UFUNCTION()
	void HandleInventorySlotUpdated(int32 SlotIndex);

	UFUNCTION()
	void HandleInventoryReset();

	TWeakObjectPtr<ACraftingStation> Station;
	TWeakObjectPtr<UInventoryComponent> Inventory;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCraftingRecipeRowWidget>> Rows;

	int32 HighlightedIndex = INDEX_NONE;
	bool bRecipeOpen = false;

	TWeakObjectPtr<UInventoryComponent> HoveredInventory;
	int32 HoveredSlotIndex = INDEX_NONE;
};
