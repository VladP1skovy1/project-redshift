#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CollectiblesMenuWidget.generated.h"

class UCollectibleDefinition;
class UCollectibleListEntryWidget;
class UCollectiblesComponent;
class UPanelWidget;
class URichTextBlock;
class UScrollBox;
class UTextBlock;
class UWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCollectiblesCloseRequested);

/**
 * Full-screen 3-panel collectibles menu base widget:
 *  - Left panel (thin): scrollable list of collected entry names (CollectiblesListBox)
 *  - Middle panel (widest): selected collectible title, rich-formatted content text, and future images
 *  - Right panel (thin): rich-formatted metadata text for the selected collectible
 */
UCLASS(Abstract)
class EMPTY_API UCollectiblesMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	UCollectiblesMenuWidget(const FObjectInitializer& ObjectInitializer);

	/** Fired when the user presses Escape while the collectibles menu is open. */
	UPROPERTY(BlueprintAssignable, Category = "Collectibles|Events")
	FOnCollectiblesCloseRequested OnCloseRequested;

protected:

	/** Left panel container populated with UCollectibleListEntryWidget rows (can be a VerticalBox or ScrollBox). */
	UPROPERTY(BlueprintReadOnly, Category = "Collectibles|UI", meta = (BindWidget))
	TObjectPtr<UPanelWidget> CollectiblesListBox;

	/** Middle panel rich text block displaying the selected collectible's formatted ContentText (supports future inline images via RichTextBlockImageDecorator). */
	UPROPERTY(BlueprintReadOnly, Category = "Collectibles|UI", meta = (BindWidget))
	TObjectPtr<URichTextBlock> ContentRichText;

	/** Right panel rich text block displaying the selected collectible's formatted MetadataText. */
	UPROPERTY(BlueprintReadOnly, Category = "Collectibles|UI", meta = (BindWidget))
	TObjectPtr<URichTextBlock> MetadataRichText;

	/** Optional header in the middle panel showing the selected collectible's DisplayName. */
	UPROPERTY(BlueprintReadOnly, Category = "Collectibles|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SelectedTitleText;

	/** Optional container in the middle panel for standalone ContentImages attached to a UCollectibleDefinition. */
	UPROPERTY(BlueprintReadOnly, Category = "Collectibles|UI", meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> ContentImagesBox;

	/** Optional scroll box wrapping the middle content pane (auto-scrolls to top on selection change). */
	UPROPERTY(BlueprintReadOnly, Category = "Collectibles|UI", meta = (BindWidgetOptional))
	TObjectPtr<UScrollBox> ContentScrollBox;

	/** Optional scroll box wrapping the right metadata pane (auto-scrolls to top on selection change). */
	UPROPERTY(BlueprintReadOnly, Category = "Collectibles|UI", meta = (BindWidgetOptional))
	TObjectPtr<UScrollBox> MetadataScrollBox;

	/** Optional widget shown only when no collectibles have been discovered yet. */
	UPROPERTY(BlueprintReadOnly, Category = "Collectibles|UI", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> EmptyStateWidget;

	/** Row widget Blueprint class instantiated for each entry in CollectiblesListBox. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Collectibles|UI")
	TSubclassOf<UCollectibleListEntryWidget> EntryWidgetClass;

	/** Placeholder text shown in ContentRichText when no collectibles have been collected yet (if EmptyStateWidget is not bound). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Collectibles|UI")
	FText EmptyContentPlaceholder;

	//~ Begin UUserWidget Interface
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	//~ End UUserWidget Interface

public:

	/** Opens the menu bound to InCollectiblesComponent, optionally selecting InitialSelection. */
	UFUNCTION(BlueprintCallable, Category = "Collectibles|UI")
	void ShowMenu(UCollectiblesComponent* InCollectiblesComponent, const UCollectibleDefinition* InitialSelection = nullptr);

	/** Closes the menu and unbinds component delegates. */
	UFUNCTION(BlueprintCallable, Category = "Collectibles|UI")
	void HideMenu();

	/** Displays Definition in the middle and right panels and highlights its entry in the left list. */
	UFUNCTION(BlueprintCallable, Category = "Collectibles|UI")
	void SelectCollectible(const UCollectibleDefinition* Definition);

private:

	void BindToComponent(UCollectiblesComponent* InCollectiblesComponent);
	void UnbindComponent();
	void RebuildList();
	void PopulateContentImages(const UCollectibleDefinition* Definition);
	void UpdateEmptyState(bool bHasCollectibles);

	UFUNCTION()
	void HandleCollectibleAdded(const UCollectibleDefinition* AddedCollectible);

	UFUNCTION()
	void HandleCollectiblesReset();

	void HandleEntryClicked(const UCollectibleDefinition* ClickedCollectible);

	TWeakObjectPtr<UCollectiblesComponent> BoundComponent;
	TWeakObjectPtr<const UCollectibleDefinition> SelectedCollectible;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCollectibleListEntryWidget>> EntryWidgets;
};
