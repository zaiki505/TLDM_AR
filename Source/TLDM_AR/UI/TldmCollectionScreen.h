#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "TldmCollectionScreen.generated.h"

class UVerticalBox;
class UHorizontalBox;
class UTextBlock;

/**
 * Collection Explorer: search bar, category chips and a single column of large exhibit cards.
 * Cards have a fixed height and a footer pinned to the bottom, so every card is the same size
 * regardless of how long its text is.
 */
UCLASS()
class TLDM_AR_API UTldmCollectionScreen : public UTldmScreen
{
	GENERATED_BODY()

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;

private:
	void RefreshChips();
	void RefreshGrid();
	bool PassesFilter(const FTldmExhibit& Exhibit) const;
	UWidget* MakeCard(int32 Index, const FTldmExhibit& Exhibit);

	UPROPERTY() TObjectPtr<UVerticalBox> List;
	UPROPERTY() TObjectPtr<UHorizontalBox> ChipRow;
	UPROPERTY() TObjectPtr<UTextBlock> CountText;

	FString Query;
	FString Filter = TEXT("All");
	bool bPopActiveChip = false;
};
