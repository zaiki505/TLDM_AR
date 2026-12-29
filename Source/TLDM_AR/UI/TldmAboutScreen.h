#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "TldmAboutScreen.generated.h"

/** About tab: four rows, each opening its own page (progress, how to play, settings, team). */
UCLASS()
class TLDM_AR_API UTldmAboutScreen : public UTldmScreen
{
	GENERATED_BODY()

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildMain(UCanvasPanel* Root);
	void BuildProgress(UVerticalBox* Content);
	void BuildGuide(UVerticalBox* Content);
	void BuildSettings(UVerticalBox* Content);
	void BuildTeam(UVerticalBox* Content);
	UWidget* MakePageRow(const FString& Title, const FString& Text, ETldmAboutPage Page);
	/** One vehicle: points, and how far they reach towards each skin. */
	UWidget* MakeVehicleProgress(int32 Index, const FTldmExhibit& Exhibit);
	/** Version, last check and the buttons. Changes when a check ends. */
	void RefreshUpdates();
	/** Clearing progress takes two taps, so a stray touch cannot wipe it. */
	void RefreshClear(bool bArmed, bool bCleared);

	UPROPERTY() TObjectPtr<UVerticalBox> UpdateArea;
	UPROPERTY() TObjectPtr<UVerticalBox> ClearArea;
	int32 SeenUpdateRevision = -1;
};
