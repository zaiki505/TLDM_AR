#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "TldmHomeScreen.generated.h"

/**
 * Museum Welcome page.
 * Order follows what a visitor needs first: where am I (header), what can I do (hero + one primary action),
 * what is here (fleet strip), how does it work (three short steps).
 */
UCLASS()
class TLDM_AR_API UTldmHomeScreen : public UTldmScreen
{
	GENERATED_BODY()

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	/** Shows the "update available" card when the GitHub check finds a newer release. */
	void RefreshUpdateBanner();

	UWidget* MakeHeader();
	UWidget* MakeHeroCard(int32 FeaturedIndex);
	UWidget* MakeFleetStrip();
	UWidget* MakeFleetCard(int32 Index, const FTldmExhibit& Exhibit);

	UPROPERTY() TObjectPtr<UVerticalBox> BannerSlot;
	int32 SeenUpdateRevision = -1;
};
