#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CraftingIngredientWidget.generated.h"

class UImage;
class UTextBlock;
class UItemDefinition;

UCLASS(Abstract)
class EMPTY_API UCraftingIngredientWidget : public UUserWidget
{
	GENERATED_BODY()

protected:

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidget))
	TObjectPtr<UImage> ItemIcon;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidget))
	TObjectPtr<UTextBlock> CountText;

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style")
	FLinearColor EnoughColor = FLinearColor::White;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style")
	FLinearColor MissingColor = FLinearColor(0.35f, 0.35f, 0.35f, 1.0f);

public:

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void SetIngredient(const UItemDefinition* Item, int32 OwnedQuantity, int32 RequiredQuantity);

	UFUNCTION(BlueprintPure, Category = "Crafting|UI")
	bool HasEnough() const { return bHasEnough; }

protected:

	UFUNCTION(BlueprintImplementableEvent, Category = "Crafting|UI", meta = (DisplayName = "On Ingredient Updated"))
	void BP_OnIngredientUpdated(const UItemDefinition* Item, int32 OwnedQuantity, int32 RequiredQuantity, bool bEnough);

private:

	bool bHasEnough = false;
};
