#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CollectibleDefinition.generated.h"

class UStaticMesh;
class UTexture2D;

/**
 * Immutable static data describing a text collectible entry (note, journal page, log, inscription).
 * Shared between world pickup actors and the player's collectibles menu.
 */
UCLASS(BlueprintType, Const)
class EMPTY_API UCollectibleDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	/** Stable identifier for lookups, deduplication, and future save/load. Defaults to asset name if None. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Collectible|Identity")
	FName CollectibleId;

	/** Title shown in the collectibles list, reading pane header, and world interaction prompt. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Collectible|Identity")
	FText DisplayName;

	/**
	 * Main body text displayed in the center panel.
	 * Supports multiline text and Unreal Rich Text markup (e.g., <Bold>...</>, <Italic>...</>, and future <img id="..."/>).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Collectible|Content", meta = (MultiLine = true))
	FText ContentText;

	/**
	 * Secondary metadata text displayed in the right panel (e.g., author, date, location, catalog entry).
	 * Supports multiline text and Unreal Rich Text markup.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Collectible|Content", meta = (MultiLine = true))
	FText MetadataText;

	/** Optional standalone images displayed in the center content panel alongside ContentText. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Collectible|Content")
	TArray<TObjectPtr<UTexture2D>> ContentImages;

	/** Default 3D static mesh displayed by AWorldCollectibleActor in the level. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Collectible|Visuals")
	TObjectPtr<UStaticMesh> WorldMesh = nullptr;

	/** Optional sort priority for future ordering or chapter grouping (lower values sort first). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Collectible|Classification")
	int32 SortOrder = 0;

public:

	/** Returns CollectibleId if explicitly configured, otherwise falls back to the asset FName. */
	UFUNCTION(BlueprintPure, Category = "Collectible")
	FName GetEffectiveCollectibleId() const { return CollectibleId.IsNone() ? GetFName() : CollectibleId; }

	/** Returns DisplayName if non-empty, otherwise falls back to the asset identifier. */
	UFUNCTION(BlueprintPure, Category = "Collectible")
	FText GetEffectiveDisplayName() const;

	//~ Begin UObject Interface
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
	//~ End UObject Interface
};
