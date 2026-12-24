#include "Collectibles/UI/CollectibleListEntryWidget.h"
#include "Collectibles/Data/CollectibleDefinition.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

void UCollectibleListEntryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (EntryButton)
	{
		EntryButton->OnClicked.AddDynamic(this, &UCollectibleListEntryWidget::HandleButtonClicked);
	}
}

void UCollectibleListEntryWidget::InitializeEntry(const UCollectibleDefinition* InDefinition)
{
	CollectibleDefinition = InDefinition;

	if (EntryNameText)
	{
		EntryNameText->SetText(InDefinition ? InDefinition->GetEffectiveDisplayName() : FText::GetEmpty());
	}

	SetSelected(false);
}

void UCollectibleListEntryWidget::SetSelected(bool bInSelected)
{
	bIsSelected = bInSelected;

	if (SelectionBorder)
	{
		SelectionBorder->SetBrushColor(bIsSelected ? SelectedBorderColor : NormalBorderColor);
	}

	BP_OnSelectionChanged(bIsSelected);
}

void UCollectibleListEntryWidget::HandleButtonClicked()
{
	if (const UCollectibleDefinition* Def = CollectibleDefinition.Get())
	{
		OnEntryClicked.ExecuteIfBound(Def);
	}
}
