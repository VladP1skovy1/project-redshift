#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Crafting/CraftingTypes.h"
#include "CraftingRecipeScreenWidget.generated.h"

class UImage;
class UTextBlock;
class UHorizontalBox;
class UCraftingRecipe;
class UCraftingRecipeRowWidget;
class UCraftingArrowWidget;
class UInventoryComponent;
class AWorldItemActor;

DECLARE_DELEGATE(FOnCraftingRecipeScreenFinished);

UCLASS(Abstract)
class EMPTY_API UCraftingRecipeScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	FOnCraftingRecipeScreenFinished OnFinished;

protected:

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidget))
	TObjectPtr<UCraftingRecipeRowWidget> RecipeRow;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidget))
	TObjectPtr<UImage> ResultIcon;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidget))
	TObjectPtr<UHorizontalBox> ArrowsBox;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ResultNameText;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|UI")
	TSubclassOf<UCraftingArrowWidget> ArrowWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style", meta = (ClampMin = "0.05", Units = "s"))
	float CraftFlashTime = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style", meta = (ClampMin = "1.0"))
	float CraftFlashScale = 1.3f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style")
	FLinearColor CraftFlashColor = FLinearColor(1.0f, 0.8f, 0.4f, 1.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style", meta = (ClampMin = "0.0"))
	float ArrowSpacing = 8.0f;

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Crafting|Events", meta = (DisplayName = "On Correct Arrow"))
	void BP_OnCorrectArrow(ECraftArrow Arrow, int32 CurrentProgress, int32 Total);

	UFUNCTION(BlueprintImplementableEvent, Category = "Crafting|Events", meta = (DisplayName = "On Wrong Arrow"))
	void BP_OnWrongArrow(ECraftArrow Arrow);

	UFUNCTION(BlueprintImplementableEvent, Category = "Crafting|Events", meta = (DisplayName = "On Crafted"))
	void BP_OnCrafted(const UCraftingRecipe* CraftedRecipe);

public:

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void OpenRecipe(UCraftingRecipe* InRecipe, UInventoryComponent* InInventory, TSubclassOf<AWorldItemActor> InDropActorClass);

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void CloseRecipe();

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void RefreshRecipe();

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void HandleArrowInput(ECraftArrow Arrow);

	UFUNCTION(BlueprintPure, Category = "Crafting|UI")
	bool IsBusy() const { return FlashTimeLeft > 0.0f; }

	UFUNCTION(BlueprintPure, Category = "Crafting|UI")
	UCraftingRecipe* GetRecipe() const { return Recipe; }

private:

	void BuildArrows();
	void ResetProgress();
	void CompleteCraft();
	void SetFlashAmount(float Amount);

	UPROPERTY(Transient)
	TObjectPtr<UCraftingRecipe> Recipe;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCraftingArrowWidget>> Arrows;

	TWeakObjectPtr<UInventoryComponent> Inventory;
	TSubclassOf<AWorldItemActor> DropActorClass;

	int32 Progress = 0;
	float FlashTimeLeft = 0.0f;
	bool bReturnAfterFlash = false;
	bool bResetAfterFlash = false;
};
