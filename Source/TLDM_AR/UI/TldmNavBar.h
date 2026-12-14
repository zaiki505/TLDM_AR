#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "UI/TldmTouchPad.h"
#include "TldmNavBar.generated.h"

class UBackgroundBlur;
class UCanvasPanel;
class UCanvasPanelSlot;
class UImage;
class UTextBlock;

/**
 * Floating glass tab bar: Home, Collection, About.
 *
 * It is one persistent widget above every page, not part of each page. That way it stays still while
 * pages slide underneath it, and its highlight pill can glide from tab to tab instead of jumping.
 * Pages it does not belong to (Detail, AR, splash) make it sink out of view.
 *
 * Touch: tap a tab, or press and drag along the bar. The pill grows under the finger, follows it
 * with a springy lag, stretches with the drag speed, and snaps to the nearest tab on release.
 *
 * It also owns a full-screen blur layer under the bar, pulsed during page slides as a stand-in
 * for motion blur (Unreal UI has no directional blur).
 */
UCLASS()
class TLDM_AR_API UTldmNavBar : public UTldmScreen
{
	GENERATED_BODY()

public:
	/** Moves the pill to the page's tab, or hides the bar for pages without a tab. */
	void SetActiveScreen(ETldmScreen Screen);
	/** Blur peaks halfway through Duration and fades out again. */
	void PulseMotionBlur(float Duration);

	/** Tab position of a page, or INDEX_NONE if the page has no tab. */
	static int32 TabIndexOf(ETldmScreen Screen);

	static constexpr float BarHeight = 132.f;

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void HandlePad(ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size);
	void MovePillTo(int32 Index, bool bBounce);
	void RefreshTabColors();
	float GetTabWidth() const;

	UPROPERTY() TObjectPtr<UBackgroundBlur> MotionBlur;
	UPROPERTY() TObjectPtr<UWidget> Bar;
	UPROPERTY() TObjectPtr<UCanvasPanel> PillCanvas;
	UPROPERTY() TObjectPtr<UWidget> Pill;
	UPROPERTY() TObjectPtr<UCanvasPanelSlot> PillSlot;
	UPROPERTY() TArray<TObjectPtr<UImage>> TabIcons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TabLabels;

	int32 ActiveIndex = 0;
	bool bShown = false;
	bool bPillPlaced = false;
	float LastCanvasWidth = 0.f;

	// Drag state
	bool bPressed = false;
	bool bDragging = false;
	float PressX = 0.f;
	float LastDragX = 0.f;
	float SinceLastMove = 0.f;
	FVector2D PillOffset = FVector2D::ZeroVector;

	float BlurTime = -1.f;
	float BlurDuration = 0.2f;
};
