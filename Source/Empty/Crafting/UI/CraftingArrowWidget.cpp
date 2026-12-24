#include "Crafting/UI/CraftingArrowWidget.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"

void UCraftingArrowWidget::SetArrow(ECraftArrow InArrow)
{
	Arrow = InArrow;

	UTexture2D* Texture = nullptr;
	switch (Arrow)
	{
	case ECraftArrow::Up:
		Texture = UpTexture;
		break;
	case ECraftArrow::Down:
		Texture = DownTexture;
		break;
	case ECraftArrow::Left:
		Texture = LeftTexture;
		break;
	case ECraftArrow::Right:
		Texture = RightTexture;
		break;
	}

	if (ArrowImage && Texture)
	{
		ArrowImage->SetBrushFromTexture(Texture, false);
	}

	ApplyColor();
}

void UCraftingArrowWidget::SetDone(bool bInDone)
{
	bDone = bInDone;
	WrongTimeLeft = 0.0f;
	ApplyColor();
	BP_OnArrowStateChanged(bDone);
}

void UCraftingArrowWidget::PlayWrongFlash()
{
	WrongTimeLeft = WrongFlashTime;
	ApplyColor();
}

void UCraftingArrowWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (WrongTimeLeft > 0.0f)
	{
		WrongTimeLeft = FMath::Max(0.0f, WrongTimeLeft - InDeltaTime);
		ApplyColor();
	}
}

void UCraftingArrowWidget::ApplyColor()
{
	if (!ArrowImage)
	{
		return;
	}

	const FLinearColor BaseColor = bDone ? DoneColor : PendingColor;
	const float Alpha = WrongFlashTime > 0.0f ? WrongTimeLeft / WrongFlashTime : 0.0f;
	ArrowImage->SetColorAndOpacity(FMath::Lerp(BaseColor, WrongColor, Alpha));
}
