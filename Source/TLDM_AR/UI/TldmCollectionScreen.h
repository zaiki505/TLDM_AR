#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "TldmCollectionScreen.generated.h"

class UTldmTextField;

/** Every vehicle as one full-width band with its picture. Search and a filter by kind narrow the list. */
UCLASS()
class TLDM_AR_API UTldmCollectionScreen : public UTldmScreen
{
	GENERATED_BODY()

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;

private:
	void RefreshList();
	bool PassesFilter(const FTldmExhibit& Exhibit) const;
	UWidget* MakeBand(int32 Index, const FTldmExhibit& Exhibit);

	UPROPERTY() TObjectPtr<UVerticalBox> List;
	UPROPERTY() TObjectPtr<UTldmTextField> Search;
	UPROPERTY() TObjectPtr<UWidget> ClearButton;
	FString Query;
	FString Filter = TEXT("All");
};
