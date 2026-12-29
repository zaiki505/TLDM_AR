#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "TldmDetailScreen.generated.h"

class UTldmTurnScale;

/** Exhibit page: the vehicle on a turntable, its three levels, its skins and its story. Start in AR stays at the bottom. */
UCLASS()
class TLDM_AR_API UTldmDetailScreen : public UTldmScreen
{
	GENERATED_BODY()

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UWidget* MakeTurntable();
	/** One of the three levels, with what the visitor has done there. Opens AR at that level. */
	UWidget* MakeLevelRow(ETldmARMode Level, const FString& Title, const FString& Status, int32 Done, int32 Total);
	/** Four skins, two in a row. The chosen one is outlined, locked ones show the points still needed. */
	void RebuildSkins();

	UPROPERTY() TObjectPtr<UVerticalBox> SkinArea;
	UPROPERTY() TObjectPtr<UTldmTurnScale> TurnScale;
	UPROPERTY() TObjectPtr<UWidget> SmallTitle;       // beside Back, once the name has scrolled away
	UPROPERTY() TObjectPtr<UScrollBox> Scroll;
	float LastDragX = 0.f;
	FVector2D DragStart = FVector2D::ZeroVector;      // on the screen, in layout units
	float DragScroll = 0.f;
	float IdleTime = 0.f;
	bool bDragging = false;
	bool bTurning = false;                            // the finger moved sideways: the vehicle turns
	bool bScrolling = false;                          // it moved up or down: the page scrolls
};
