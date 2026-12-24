#include "Collectibles/UI/CollectiblesMenuWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Collectibles/Components/CollectiblesComponent.h"
#include "Collectibles/Data/CollectibleDefinition.h"
#include "Collectibles/UI/CollectibleListEntryWidget.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/RichTextBlock.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Empty.h"

UCollectiblesMenuWidget::UCollectiblesMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
	EmptyContentPlaceholder = NSLOCTEXT("Collectibles", "EmptyContentPlaceholder", "No collectibles discovered yet.");
}

void UCollectiblesMenuWidget::NativeDestruct()
{
	UnbindComponent();
	Super::NativeDestruct();
}

FReply UCollectiblesMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		OnCloseRequested.Broadcast();
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UCollectiblesMenuWidget::ShowMenu(
	UCollectiblesComponent* InCollectiblesComponent,
	const UCollectibleDefinition* InitialSelection)
{
	BindToComponent(InCollectiblesComponent);
	RebuildList();

	const UCollectibleDefinition* TargetSelection = nullptr;
	if (InitialSelection && InCollectiblesComponent && InCollectiblesComponent->HasCollected(InitialSelection))
	{
		TargetSelection = InitialSelection;
	}
	else if (SelectedCollectible.IsValid() && InCollectiblesComponent && InCollectiblesComponent->HasCollected(SelectedCollectible.Get()))
	{
		TargetSelection = SelectedCollectible.Get();
	}
	else if (InCollectiblesComponent && InCollectiblesComponent->GetCollectedCount() > 0)
	{
		TargetSelection = InCollectiblesComponent->GetCollectibleAt(0);
	}

	SelectCollectible(TargetSelection);
	SetVisibility(ESlateVisibility::Visible);
}

void UCollectiblesMenuWidget::HideMenu()
{
	UnbindComponent();
	SetVisibility(ESlateVisibility::Collapsed);
}

void UCollectiblesMenuWidget::SelectCollectible(const UCollectibleDefinition* Definition)
{
	SelectedCollectible = Definition;

	const bool bHasSelection = (Definition != nullptr);
	UpdateEmptyState(bHasSelection);

	if (SelectedTitleText)
	{
		SelectedTitleText->SetText(bHasSelection ? Definition->GetEffectiveDisplayName() : FText::GetEmpty());
		SelectedTitleText->SetVisibility(bHasSelection ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (ContentRichText)
	{
		if (bHasSelection)
		{
			ContentRichText->SetText(Definition->ContentText);
			ContentRichText->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
		else if (!EmptyStateWidget)
		{
			ContentRichText->SetText(EmptyContentPlaceholder);
			ContentRichText->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
		else
		{
			ContentRichText->SetText(FText::GetEmpty());
			ContentRichText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (MetadataRichText)
	{
		MetadataRichText->SetText(bHasSelection ? Definition->MetadataText : FText::GetEmpty());
		MetadataRichText->SetVisibility(bHasSelection ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	PopulateContentImages(Definition);

	if (ContentScrollBox)
	{
		ContentScrollBox->ScrollToStart();
	}

	if (MetadataScrollBox)
	{
		MetadataScrollBox->ScrollToStart();
	}

	for (UCollectibleListEntryWidget* EntryWidget : EntryWidgets)
	{
		if (EntryWidget)
		{
			EntryWidget->SetSelected(EntryWidget->GetCollectibleDefinition() == Definition);
		}
	}
}

void UCollectiblesMenuWidget::BindToComponent(UCollectiblesComponent* InCollectiblesComponent)
{
	if (BoundComponent.Get() == InCollectiblesComponent)
	{
		return;
	}

	UnbindComponent();
	BoundComponent = InCollectiblesComponent;

	if (BoundComponent.IsValid())
	{
		BoundComponent->OnCollectibleAdded.AddDynamic(this, &UCollectiblesMenuWidget::HandleCollectibleAdded);
		BoundComponent->OnCollectiblesReset.AddDynamic(this, &UCollectiblesMenuWidget::HandleCollectiblesReset);
	}
}

void UCollectiblesMenuWidget::UnbindComponent()
{
	if (BoundComponent.IsValid())
	{
		BoundComponent->OnCollectibleAdded.RemoveDynamic(this, &UCollectiblesMenuWidget::HandleCollectibleAdded);
		BoundComponent->OnCollectiblesReset.RemoveDynamic(this, &UCollectiblesMenuWidget::HandleCollectiblesReset);
	}

	BoundComponent.Reset();
}

void UCollectiblesMenuWidget::RebuildList()
{
	if (!CollectiblesListBox)
	{
		return;
	}

	CollectiblesListBox->ClearChildren();
	EntryWidgets.Reset();

	if (!BoundComponent.IsValid())
	{
		return;
	}

	if (!EntryWidgetClass)
	{
		UE_LOG(LogEmpty, Warning, TEXT("UCollectiblesMenuWidget::RebuildList - EntryWidgetClass is not assigned on '%s'."), *GetName());
		return;
	}

	const TArray<TObjectPtr<const UCollectibleDefinition>>& Entries = BoundComponent->GetCollectedEntries();
	EntryWidgets.Reserve(Entries.Num());

	for (const TObjectPtr<const UCollectibleDefinition>& Def : Entries)
	{
		if (!Def)
		{
			continue;
		}

		UCollectibleListEntryWidget* RowWidget = CreateWidget<UCollectibleListEntryWidget>(GetOwningPlayer(), EntryWidgetClass);
		if (!RowWidget)
		{
			continue;
		}

		RowWidget->InitializeEntry(Def.Get());
		RowWidget->OnEntryClicked.BindUObject(this, &UCollectiblesMenuWidget::HandleEntryClicked);
		CollectiblesListBox->AddChild(RowWidget);
		EntryWidgets.Add(RowWidget);
	}
}

void UCollectiblesMenuWidget::PopulateContentImages(const UCollectibleDefinition* Definition)
{
	if (!ContentImagesBox)
	{
		return;
	}

	ContentImagesBox->ClearChildren();

	if (!Definition || Definition->ContentImages.IsEmpty() || !WidgetTree)
	{
		ContentImagesBox->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	int32 AddedCount = 0;
	for (const TObjectPtr<UTexture2D>& Texture : Definition->ContentImages)
	{
		if (!Texture)
		{
			continue;
		}

		UImage* ImageWidget = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		if (ImageWidget)
		{
			ImageWidget->SetBrushFromTexture(Texture.Get(), true);
			ContentImagesBox->AddChild(ImageWidget);
			++AddedCount;
		}
	}

	ContentImagesBox->SetVisibility(AddedCount > 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UCollectiblesMenuWidget::UpdateEmptyState(bool bHasCollectibles)
{
	if (EmptyStateWidget)
	{
		EmptyStateWidget->SetVisibility(bHasCollectibles ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
}

void UCollectiblesMenuWidget::HandleCollectibleAdded(const UCollectibleDefinition* AddedCollectible)
{
	RebuildList();

	if (!SelectedCollectible.IsValid() && AddedCollectible)
	{
		SelectCollectible(AddedCollectible);
	}
	else
	{
		// Re-apply selection highlight on rebuilt rows.
		for (UCollectibleListEntryWidget* EntryWidget : EntryWidgets)
		{
			if (EntryWidget)
			{
				EntryWidget->SetSelected(EntryWidget->GetCollectibleDefinition() == SelectedCollectible.Get());
			}
		}
	}
}

void UCollectiblesMenuWidget::HandleCollectiblesReset()
{
	RebuildList();
	SelectCollectible(nullptr);
}

void UCollectiblesMenuWidget::HandleEntryClicked(const UCollectibleDefinition* ClickedCollectible)
{
	SelectCollectible(ClickedCollectible);
}
