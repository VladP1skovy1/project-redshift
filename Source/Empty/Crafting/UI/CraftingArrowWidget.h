#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Crafting/CraftingTypes.h"
#include "CraftingArrowWidget.generated.h"

class UImage;
class UTexture2D;

UCLASS(Abstract)
class EMPTY_API UCraftingArrowWidget : public UUserWidget
{
	GENERATED_BODY()

protected:

	UPROPERTY(BlueprintReadOnly, Category = "Crafting|UI", meta = (BindWidget))
	TObjectPtr<UImage> ArrowImage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Textures")
	TObjectPtr<UTexture2D> UpTexture;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Textures")
	TObjectPtr<UTexture2D> DownTexture;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Textures")
	TObjectPtr<UTexture2D> LeftTexture;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Textures")
	TObjectPtr<UTexture2D> RightTexture;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style")
	FLinearColor PendingColor = FLinearColor(1.0f, 1.0f, 1.0f, 0.45f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style")
	FLinearColor DoneColor = FLinearColor(1.0f, 0.6f, 0.15f, 1.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style")
	FLinearColor WrongColor = FLinearColor(1.0f, 0.25f, 0.25f, 1.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Crafting|Style", meta = (ClampMin = "0.01", Units = "s"))
	float WrongFlashTime = 0.25f;

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Crafting|UI", meta = (DisplayName = "On Arrow State Changed"))
	void BP_OnArrowStateChanged(bool bIsDone);

public:

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void SetArrow(ECraftArrow InArrow);

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void SetDone(bool bInDone);

	UFUNCTION(BlueprintCallable, Category = "Crafting|UI")
	void PlayWrongFlash();

	UFUNCTION(BlueprintPure, Category = "Crafting|UI")
	ECraftArrow GetArrow() const { return Arrow; }

	UFUNCTION(BlueprintPure, Category = "Crafting|UI")
	bool IsDone() const { return bDone; }

private:

	void ApplyColor();

	ECraftArrow Arrow = ECraftArrow::Up;
	bool bDone = false;
	float WrongTimeLeft = 0.0f;
};
