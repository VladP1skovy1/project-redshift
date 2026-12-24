#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CraftingRecipeRowWidget.generated.h"

class UBorder;
class UHorizontalBox;
class UImage;
class UTextBlock;
class UCraftingRecipe;
class UCraftingIngredientWidget;
class UInventoryComponent;

DECLARE_DELEGATE_OneParam(FOnCraftingRowEvent, int32);

UCLASS(Abstract)
class EMPTY_API UCraftingRecipeRowWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	FOnCraftingRowEvent OnRowHovered;
	FOnCraftingRowEvent OnRowClicked;

protected:

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidget))
	TObjectPtr<UBorder> RowBorder;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidget))
	TObjectPtr<UHorizontalBox> IngredientsBox;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidget))
	TObjectPtr<UImage> OutputIcon;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> OutputCountText;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> OutputNameText;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|UI")
	TSubclassOf<UCraftingIngredientWidget> IngredientWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style")
	FLinearColor AvailableBackground = FLinearColor(0.05f, 0.05f, 0.05f, 0.75f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style")
	FLinearColor UnavailableBackground = FLinearColor(0.02f, 0.02f, 0.02f, 0.5f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style")
	FLinearColor HighlightedBackground = FLinearColor(0.9f, 0.45f, 0.05f, 0.85f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style")
	FLinearColor AvailableOutputColor = FLinearColor::White;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style")
	FLinearColor UnavailableOutputColor = FLinearColor(0.35f, 0.35f, 0.35f, 1.0f);

	virtual void NativeConstruct() override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Crafting|UI", meta = (DisplayName = "On Row State Changed"))
	void BP_OnRowStateChanged(bool bIsCraftable, bool bIsHighlighted);

public:

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void InitRow(UCraftingRecipe* InRecipe, int32 InRowIndex);

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void RefreshRow(const UInventoryComponent* Inventory);

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void SetHighlighted(bool bInHighlighted);

	UFUNCTION(BlueprintPure, Category = "Crafting|UI")
	bool IsCraftable() const { return bCraftable; }

	UFUNCTION(BlueprintPure, Category = "Crafting|UI")
	UCraftingRecipe* GetRecipe() const { return Recipe; }

private:

	void BuildIngredients();
	void ApplyVisualState();

	UPROPERTY(Transient)
	TObjectPtr<UCraftingRecipe> Recipe;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCraftingIngredientWidget>> IngredientWidgets;

	int32 RowIndex = INDEX_NONE;
	bool bCraftable = false;
	bool bHighlighted = false;
};
