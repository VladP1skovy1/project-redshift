#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CollectibleListEntryWidget.generated.h"

class UBorder;
class UButton;
class UCollectibleDefinition;
class UTextBlock;

DECLARE_DELEGATE_OneParam(FOnCollectibleEntryClicked, const UCollectibleDefinition* /*Collectible*/);

/**
 * Selectable row widget displayed in the left panel of the collectibles menu.
 * Shows a collectible's name and notifies the parent menu when clicked.
 */
UCLASS(Abstract)
class EMPTY_API UCollectibleListEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Fired when the player clicks this collectible entry. */
	FOnCollectibleEntryClicked OnEntryClicked;

protected:

	/** Clickable button wrapping this list entry. */
	UPROPERTY(BlueprintReadOnly, Category = "Collectibles|UI", meta = (BindWidget))
	TObjectPtr<UButton> EntryButton;

	/** Text label displaying the collectible's DisplayName. */
	UPROPERTY(BlueprintReadOnly, Category = "Collectibles|UI", meta = (BindWidget))
	TObjectPtr<UTextBlock> EntryNameText;

	/** Optional background border tinted to show selected vs unselected state. */
	UPROPERTY(BlueprintReadOnly, Category = "Collectibles|UI", meta = (BindWidgetOptional))
	TObjectPtr<UBorder> SelectionBorder;

	/** Border tint when this entry is not selected. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Collectibles|Style")
	FLinearColor NormalBorderColor = FLinearColor(0.10f, 0.10f, 0.12f, 0.85f);

	/** Border tint when this entry is currently selected. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Collectibles|Style")
	FLinearColor SelectedBorderColor = FLinearColor(0.26f, 0.48f, 0.78f, 1.00f);

	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	//~ End UUserWidget Interface

	/** Optional Blueprint hook triggered whenever selection state changes (useful for custom animations/text colors). */
	UFUNCTION(BlueprintImplementableEvent, Category = "Collectibles|UI", meta = (DisplayName = "On Selection Changed"))
	void BP_OnSelectionChanged(bool bInSelected);

public:

	/** Configures this row for InDefinition and sets its initial unselected visual state. */
	UFUNCTION(BlueprintCallable, Category = "Collectibles|UI")
	void InitializeEntry(const UCollectibleDefinition* InDefinition);

	/** Updates this row's selected visual state. */
	UFUNCTION(BlueprintCallable, Category = "Collectibles|UI")
	void SetSelected(bool bInSelected);

	/** Returns the collectible definition represented by this row. */
	UFUNCTION(BlueprintPure, Category = "Collectibles|UI")
	const UCollectibleDefinition* GetCollectibleDefinition() const { return CollectibleDefinition.Get(); }

private:

	UFUNCTION()
	void HandleButtonClicked();

	TWeakObjectPtr<const UCollectibleDefinition> CollectibleDefinition;
	bool bIsSelected = false;
};
