#pragma once

#include "CoreMinimal.h"
#include "UI/TldmScreen.h"
#include "UI/TldmTouchPad.h"
#include "AR/TldmColors.h"
#include "TldmNavBar.generated.h"

class UBackgroundBlur;
class UCanvasPanel;
class UCanvasPanelSlot;
class UImage;
class UTextBlock;
class UTldmBackdropCapture;

/**
 * Floating glass tab bar: Home, Collection, About.
 *
 * It is one persistent widget above every page, not part of each page. That way it stays still while
 * pages slide underneath it, and its highlight pill can glide from tab to tab instead of jumping.
 * Pages it does not belong to (Detail, AR, splash) make it sink out of view.
 *
 * The bar is drawn by one material (M_TldmGlass) that reads the page behind it,
 * softly blurs it and bends it at the rim. If the phone or the project cannot do that, the bar
 * falls back to the frosted panel the app shipped with (UBackgroundBlur, tint and rim).
 *
 * Touch: tap a tab, or press and drag along the bar. The selected pill lifts into a clear lens and
 * follows the finger, the whole bar lifts and leans toward it, and both settle with a small bounce.
 *
 * On Home it lies over the dark sea or deck, so it is dark glass there and light glass elsewhere.
 */
UCLASS()
class TLDM_AR_API UTldmNavBar : public UTldmScreen
{
	GENERATED_BODY()

public:
	/** Moves the pill to the page's tab, or hides the bar for pages without a tab. */
	void SetActiveScreen(ETldmScreen Screen);

	/** Tab position of a page, or INDEX_NONE if the page has no tab. */
	static int32 TabIndexOf(ETldmScreen Screen);

	static constexpr float BarHeight = Dp(58.f);

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void HandlePad(ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size);
	void RefreshTabColors();
	bool IsDarkGlass() const { return bOverScene || TldmColors::IsDark(); }
	void SettleBody();
	void ApplyMode();

	UPROPERTY() TObjectPtr<UWidget> Bar;            // slides in and out
	UPROPERTY() TObjectPtr<UWidget> Body;           // lifts and leans under the finger
	UPROPERTY() TObjectPtr<UWidget> Frosted;        // fallback look
	UPROPERTY() TObjectPtr<UWidget> FrostedPill;
	UPROPERTY() TObjectPtr<UCanvasPanelSlot> FrostedPillSlot;
	UPROPERTY() TObjectPtr<UImage> GlassImage;      // bent glass look
	UPROPERTY() TObjectPtr<UTldmBackdropCapture> Capture;
	UPROPERTY() TArray<TObjectPtr<UImage>> TabIcons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TabLabels;

	FTldmGlassPiece Glass;
	FTldmGlassLens Lens;
	FTldmLensTop LensTop;
	bool bShown = false;
	bool bOverScene = true;
};
