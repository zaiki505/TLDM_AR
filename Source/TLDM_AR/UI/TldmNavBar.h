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
class UMaterialInstanceDynamic;
class UTldmBackdropCapture;

/** One value on a spring, described the way designers do: response in seconds and damping ratio. */
struct FTldmGlassSpring
{
	float Value = 0.f;
	float Velocity = 0.f;
	float Target = 0.f;

	void Snap(float To) { Value = Target = To; Velocity = 0.f; }
	void Step(float Response, float DampingRatio, float DeltaTime);
};

/**
 * Floating glass tab bar: Home, Collection, About.
 *
 * It is one persistent widget above every page, not part of each page. That way it stays still while
 * pages slide underneath it, and its highlight pill can glide from tab to tab instead of jumping.
 * Pages it does not belong to (Detail, AR, splash) make it sink out of view.
 *
 * LIQUID GLASS TEST. The bar is drawn by one material (M_TldmGlass) that reads the page behind it,
 * softly blurs it and bends it at the rim. If the phone or the project cannot do that, the bar
 * falls back to the frosted panel the app shipped with (UBackgroundBlur, tint and rim).
 *
 * Touch: tap a tab, or press and drag along the bar. The selected pill lifts into a clear lens and
 * follows the finger, the whole bar lifts and leans toward it, and both settle with a small bounce.
 *
 * Test aid (not in Shipping builds): hold one tab still for 3 seconds to step through
 * bent glass, bent glass with "stat unit" timings, frosted glass with timings.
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

	static constexpr float BarHeight = 132.f;

protected:
	virtual void BuildUI(UCanvasPanel* Root) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void HandlePad(ETldmPadEvent Event, const FVector2D& Local, const FVector2D& Size);
	void SelectTab(int32 Index);
	void RefreshTabColors();
	void LeanToward(const FVector2D& Local, const FVector2D& Size);
	void SettleBody();
	void ApplyMode();
	void StepTestMode();
	void TickLens(float DeltaTime);
	void PushToMaterial();
	/** Centre of a tab, measured from the middle of the bar. */
	float TabCentre(int32 Index) const;

	UPROPERTY() TObjectPtr<UWidget> Bar;            // slides in and out
	UPROPERTY() TObjectPtr<UWidget> Body;           // lifts and leans under the finger
	UPROPERTY() TObjectPtr<UWidget> Frosted;        // fallback look
	UPROPERTY() TObjectPtr<UWidget> FrostedPill;
	UPROPERTY() TObjectPtr<UCanvasPanelSlot> FrostedPillSlot;
	UPROPERTY() TObjectPtr<UImage> GlassImage;      // bent glass look
	UPROPERTY() TObjectPtr<UTldmBackdropCapture> Capture;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GlassMaterial;
	UPROPERTY() TArray<TObjectPtr<UImage>> TabIcons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TabLabels;

	int32 ActiveIndex = 0;
	bool bShown = false;
	bool bPlaced = false;
	float BarWidth = 0.f;

	// Lens
	FTldmGlassSpring LensX;
	FTldmGlassSpring LensLift;
	FTldmGlassSpring LensSquash;
	FTldmGlassSpring Glow;
	FVector2D Touch = FVector2D::ZeroVector;
	float SinceLift = 0.f;

	// Touch
	bool bPressed = false;
	bool bDragging = false;
	bool bTestStepped = false;
	float PressX = 0.f;
	float HeldStill = 0.f;
};
