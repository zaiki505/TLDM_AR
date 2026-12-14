#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "TldmDetailScreen.generated.h"

class UTextBlock;

/** Exhibit Detail (pre-AR inspection): drag turntable, this vehicle's progress and skins, about text, sticky Explore in AR. */
UCLASS()
class TLDM_AR_API UTldmDetailScreen : public UTldmScreen
{
	GENERATED_BODY()

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UWidget* MakeTurntable();
	/** Level progress and points for this vehicle. */
	UWidget* MakeProgressCard(const FTldmExhibit& Exhibit);
	/** Skin options: unlocked ones can be chosen, locked ones show the points still needed. */
	UWidget* MakeSkinsCard(const FTldmExhibit& Exhibit);


	float LastDragX = 0.f;
	float IdleTime = 0.f;
	bool bDragging = false;
};
