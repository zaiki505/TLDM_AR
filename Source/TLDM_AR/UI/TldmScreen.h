#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/SlateWrapperTypes.h"
#include "Layout/Margin.h"
#include "Widgets/Layout/Anchors.h"
#include "Types/SlateEnums.h"
#include "Framework/Text/TextLayout.h"
#include "Core/TldmTypes.h"
#include "UI/TldmGlass.h"
#include "TldmScreen.generated.h"

class ATldmPlayerController;
class UTldmGameInstance;
class UTextBlock;
class UBorder;
class UButton;
class UVerticalBox;
class UHorizontalBox;
class UVerticalBoxSlot;
class UHorizontalBoxSlot;
class UCanvasPanel;
class UCanvasPanelSlot;
class USizeBox;
class USpacer;
class UOverlay;
class UScrollBox;
class UImage;
class UMaterialInstanceDynamic;
class UTexture;
class UTldmTouchPad;
class UTldmBackdropCapture;
class UBackgroundBlur;
class UOverlaySlot;

struct FSlateFontInfo;

/** The app's fonts, read from Content/UI/Fonts. */
enum class ETldmFont : uint8
{
	Text,      // Overpass, sentences
	TextBold,  // Overpass, labels and buttons
	Title,     // Saira, titles and values
	Number     // Saira, heavier and narrower, for the large pennant numbers
};

/**
 * Sizes are written as on the design sheets: a phone screen is 360 wide there, and every touch area is at least 48.
 * Dp turns such a size into layout units. The app is always 830 units wide (see ApplicationScale in DefaultEngine.ini).
 */
namespace TldmUI
{
	constexpr float UnitsPerDp = 2.306f;
	constexpr float Dp(float Size) { return Size * UnitsPerDp; }
	/** Px is the letter size on the design sheet. */
	FSlateFontInfo Font(ETldmFont Face, float Px);
}
using TldmUI::Dp;

/** Spring-animated render transform of one widget (see UTldmScreen::SetSpringTarget). */
struct FTldmSpringState
{
	TWeakObjectPtr<UWidget> Widget;
	FVector2D Scale = FVector2D(1.f, 1.f);
	FVector2D ScaleVelocity = FVector2D::ZeroVector;
	FVector2D ScaleTarget = FVector2D(1.f, 1.f);
	FVector2D Offset = FVector2D::ZeroVector;
	FVector2D OffsetVelocity = FVector2D::ZeroVector;
	FVector2D OffsetTarget = FVector2D::ZeroVector;
	float Stiffness = 480.f;
	float Damping = 15.f;      // about 0.35 of critical: bouncy
	bool bSettled = true;
};

/** A button that gives way under the finger and wobbles back (see UTldmScreen::TickElastic). */
struct FTldmElastic
{
	TWeakObjectPtr<UButton> Button;
	TWeakObjectPtr<UWidget> Visual;      // what moves: the button itself or the glass around it
	bool bHeld = false;
	bool bTracking = false;              // the finger has been found
	int32 Finger = INDEX_NONE;           // INDEX_NONE: the mouse
	float Held = 0.f;                    // seconds
	FVector2D Press = FVector2D::ZeroVector;   // where the finger went down, on the button at rest
	FVector2D Place = FVector2D::ZeroVector;   // where the button was on the screen at that moment
};

/** A glass blur and the corner radius it should have. Radius < 0 means pill (half its height). */
struct FTldmGlassBlur
{
	TWeakObjectPtr<UBackgroundBlur> Blur;
	float Radius = -1.f;
	float LastApplied = -1.f;
};

/** A segmented control: one bar of glass, and a lens that carries the choice (see UTldmScreen::MakeSegmented). */
struct FTldmSegmented
{
	TWeakObjectPtr<UWidget> Glass;
	FTldmGlassLens Lens;
	int32 Selected = 0;
	TFunction<void(int32)> OnSelect;
	TArray<TWeakObjectPtr<UTextBlock>> Labels;
	TArray<TWeakObjectPtr<UImage>> Icons;
	bool bPending = false;       // chosen, but the lens is still on its way
	float Waited = 0.f;
	// A finger that moves up or down scrolls the page instead.
	TWeakObjectPtr<UScrollBox> Scroll;
	bool bScrolling = false;
	float PressY = 0.f;
	float StartOffset = 0.f;
};

/**
 * The lens of a bar, drawn once more above the bar's words (see UTldmScreen::MakeLensTop). Between the two a copy of the
 * screen is taken, so the lens bends the real icons and labels. Both are collapsed at rest: a copy costs time on a phone.
 */
struct FTldmLensTop
{
	TWeakObjectPtr<UWidget> Bar;       // the glass this lens belongs to. Null if the owner calls UpdateLensTop itself
	TWeakObjectPtr<UWidget> Glass;
	TWeakObjectPtr<UWidget> Capture;
	int32 Copies = 0;                  // the first copy is ready one frame after the capture is shown
};

/** The knob of a slider. Pressed, it turns from a plain disc into a drop of clear glass that bends the track under it. */
struct FTldmSliderKnob
{
	TWeakObjectPtr<UWidget> Solid;
	TWeakObjectPtr<UWidget> Glass;
	TWeakObjectPtr<UWidget> Capture;   // copies the page with the track, before the knob is drawn
	FTldmGlassSpring Lift;             // 0 at rest, 1 while held
	int32 Copies = 0;
};

/** Progressive blur at the top and bottom of a scroll area. It grows in only when there is content past that edge. */
struct FTldmScrollEdges
{
	TWeakObjectPtr<UScrollBox> Scroll;
	TWeakObjectPtr<UWidget> Capture;
	TWeakObjectPtr<UImage> Strips[2];                      // top, bottom
	TWeakObjectPtr<UMaterialInstanceDynamic> Materials[2];
	FLinearColor Page = FLinearColor(0.f, 0.f, 0.f, 0.f);
};

/**
 * UMG buttons only accept UFUNCTION delegates, which cannot capture data.
 * This proxy turns a C++ lambda into a UFUNCTION target, so one card button
 * can say "open exhibit 2" without writing a separate handler per button.
 */
UCLASS()
class TLDM_AR_API UTldmClickProxy : public UObject
{
	GENERATED_BODY()

public:
	TFunction<void()> OnClick;
	TFunction<void(const FText&)> OnText;
	TFunction<void()> OnPress;

	UFUNCTION() void HandleClick() { if (OnClick) { OnClick(); } }
	UFUNCTION() void HandlePress() { if (OnPress) { OnPress(); } }
	UFUNCTION() void HandleTextChanged(const FText& Text) { if (OnText) { OnText(Text); } }
};

/**
 * Base for every page. Each page builds its UMG widget tree in C++ (BuildUI)
 * instead of a Widget Blueprint. That keeps all UI in text files, so the team can
 * review and merge UI changes in Git without binary .uasset conflicts.
 */
UCLASS(Abstract)
class TLDM_AR_API UTldmScreen : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Must be called before AddToViewport. */
	void InitScreen(ATldmPlayerController* InController);

	/**
	 * Page transitions, animated in NativeTick with an ease-out curve (no Widget Blueprint animations needed).
	 * PlayExit removes the page from the viewport when it finishes.
	 */
	void PlayEnter(ETldmTransition Transition);
	void PlayExit(ETldmTransition Transition);
	/**
	 * Enters side by side with the page that leaves, and moves both. The leaving page is removed at the end.
	 * It may still be moving itself: the row then carries on from where it is.
	 */
	void PlayPush(UTldmScreen* Leaving, bool bForward);
	bool IsExiting() const { return bExiting; }

	/** Space a page leaves at the bottom of its scroll content so nothing hides under the floating tab bar. */
	static constexpr float NavBarReserve = Dp(94.f);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Fill the root canvas. Called once, the first time the widget is shown. */
	virtual void BuildUI(UCanvasPanel* Root) {}

	ATldmPlayerController* GetAppController() const { return AppController; }
	UTldmGameInstance* GetTldmGameInstance() const;

	// ---- Builders -------------------------------------------------------
	/** Px is the letter size on the design sheet, as in every builder below. */
	UTextBlock* MakeText(const FString& Text, float Px, const FLinearColor& Color, ETldmFont Face = ETldmFont::Text, bool bWrap = true,
		ETextJustify::Type Justify = ETextJustify::Left);
	UBorder* MakeBox(const FLinearColor& Background, float Radius, const FMargin& InPadding, UWidget* Content = nullptr);
	UBorder* MakeOutlineBox(const FLinearColor& Background, const FLinearColor& Outline, float Radius, const FMargin& InPadding, UWidget* Content = nullptr,
		float LineWidth = Dp(1.5f));
	/** Every button is elastic: it stretches with the finger and wobbles back, and a drag on it still scrolls the page. */
	UButton* MakeButton(UWidget* Content, const FLinearColor& Background, float Radius, const FMargin& InPadding, TFunction<void()> OnClick);
	/** White PNG icon from Content/UI/Icons, tinted. Returns null if the icon file is missing. */
	UImage* MakeIcon(const FString& Icon, float Size, const FLinearColor& Color);
	/** Picture from Content/UI/Icons in its own colours. The height follows from the picture. Null if the file is missing. */
	UImage* MakePicture(const FString& Name, float Width, const FLinearColor& Tint = FLinearColor::White);
	/** Two-colour area, from the top colour to the bottom colour. */
	UWidget* MakeGradient(const FLinearColor& Top, const FLinearColor& Bottom);
	/** Icon and label side by side, centred. Either may be left out. */
	UWidget* MakeLabel(const FString& Icon, const FString& Label, float Px, const FLinearColor& Color, float IconSize = Dp(26.f));
	/** Icon above a small label, for tabs and tools. */
	UWidget* MakeStackedLabel(const FString& Icon, const FString& Label, float Px, float IconSize, const FLinearColor& Color,
		UImage** OutIcon = nullptr, UTextBlock** OutLabel = nullptr);
	/** The main button of a page: gold glass, full width, 50 high. Over a picture it bends what lies behind it. */
	UWidget* MakeMainButton(const FString& Icon, const FString& Label, TFunction<void()> OnClick, bool bOverPicture = false);
	/** Any other button on a page. */
	UWidget* MakePlainButton(const FString& Icon, const FString& Label, TFunction<void()> OnClick, const FLinearColor& Ink);
	/** Round glass Back button for pages. */
	UWidget* MakeBackButton(const FLinearColor& Page, TFunction<void()> OnClick);
	UVerticalBox* MakeVBox();
	UHorizontalBox* MakeHBox();
	USizeBox* MakeSizeBox(UWidget* Content, float Width = 0.f, float Height = 0.f);
	USpacer* MakeSpacer(float Width, float Height);
	UOverlay* MakeOverlay();
	UTldmTouchPad* MakeTouchPad();

	UVerticalBoxSlot* AddV(UVerticalBox* Box, UWidget* Child, const FMargin& InPadding = FMargin(0.f),
		EHorizontalAlignment HAlign = HAlign_Fill, bool bFill = false);
	UHorizontalBoxSlot* AddH(UHorizontalBox* Box, UWidget* Child, const FMargin& InPadding = FMargin(0.f),
		bool bFill = false, EVerticalAlignment VAlign = VAlign_Center);
	/** Adds a child that takes a share of the free width. */
	UHorizontalBoxSlot* AddShare(UHorizontalBox* Box, UWidget* Child, float Share, const FMargin& InPadding = FMargin(0.f));
	UCanvasPanelSlot* AddToCanvas(UCanvasPanel* Canvas, UWidget* Child, const FAnchors& Anchors, const FMargin& Offsets,
		const FVector2D& Alignment = FVector2D::ZeroVector, bool bAutoSize = false);
	/** Puts a widget on a canvas by its place on the design sheet, in dp. Without a size it takes its own. */
	UCanvasPanelSlot* Place(UCanvasPanel* Canvas, UWidget* Child, float X, float Y, float Width = 0.f, float Height = 0.f);
	UCanvasPanel* MakeCanvas();
	void AddToOverlay(UOverlay* Overlay, UWidget* Child, EHorizontalAlignment HAlign, EVerticalAlignment VAlign,
		const FMargin& InPadding = FMargin(0.f));

	// ---- Page scaffolding ----------------------------------------------
	/** Full-screen background plus a safe-area column. Returns the column. With bFullScreen it also runs under the status bar. */
	UVerticalBox* MakePageColumn(UCanvasPanel* Root, const FLinearColor& Background, bool bFullScreen = false);
	/** Keeps the content clear of the status bar (top) or the gesture bar (bottom). */
	UWidget* MakeSafe(UWidget* Content, bool bTop, bool bBottom);
	/** Canvas that cuts off what sticks out of it, for scenery with vehicles wider than the screen. */
	UCanvasPanel* MakeScenery();
	/** Scroll area that fills the column. Returns the inner column for content. */
	UVerticalBox* MakeScrollContent(UVerticalBox* Column, const FMargin& InPadding);
	/** Scroll box without a bar and without the engine's dark shadow lines at its ends. */
	UScrollBox* MakeScrollBox();
	// ---- Glass and motion ------------------------------------------------
	/**
	 * Frosted glass panel: a real background blur (UBackgroundBlur) with a translucent tint
	 * and a thin rim. Unreal UI cannot refract what is behind it, so the rim stands in for the glass edge.
	 * Radius >= 999 makes a pill. bDarkTone is for panels over the camera or 3D scene.
	 */
	UWidget* MakeGlass(UWidget* Content, float Radius, const FMargin& InPadding, bool bDarkTone = false);

	/**
	 * Liquid glass: bends and blurs what is behind it, takes its light from it, and glows under the finger.
	 * Needs AddBackdropCapture on the page first. Falls back to MakeGlass where bending is not possible.
	 * Tint alpha is the strength of the colour; leave it empty for clear glass. Radius >= 999 makes a pill.
	 */
	UWidget* MakeLiquidGlass(UWidget* Content, float Radius, const FMargin& InPadding, ETldmGlassKind Kind, bool bDarkTone,
		const FLinearColor& Tint = FLinearColor(0.f, 0.f, 0.f, 0.f));
	/** Liquid glass for a plain page or card of the colour Page. Needs no capture, so it is cheap in long pages. */
	UWidget* MakePageGlass(UWidget* Content, float Radius, const FLinearColor& Page, const FLinearColor& Tint = FLinearColor(0.f, 0.f, 0.f, 0.f));
	/**
	 * Puts a button with a clear background on page glass that lifts and glows while it is held. The button
	 * takes the input itself, so a drag that starts on it still scrolls the page.
	 */
	UWidget* MakeGlassButton(UButton* Button, float Radius, const FLinearColor& Page, const FLinearColor& Tint = FLinearColor(0.f, 0.f, 0.f, 0.f));
	/** The same over a picture, which the glass bends. Needs AddBackdropCapture behind it. Dark glass, or light glass in the colour of the tint. */
	UWidget* MakeLiquidButton(UButton* Button, float Radius, const FLinearColor& Tint = FLinearColor(0.f, 0.f, 0.f, 0.f));
	/** Makes another widget than the button itself stretch while the button is held. */
	void SetElasticVisual(const UButton* Button, UWidget* Visual);
	/** Copies everything drawn on this page so far, for the glass that comes after it. Fills the canvas. */
	UTldmBackdropCapture* AddBackdropCapture(UCanvasPanel* Root);
	/** The glass made for this widget, or null (also null in the frosted fallback). Do not keep the pointer. */
	FTldmGlassPiece* FindGlass(const UWidget* Root);
	/** Shows a panel with a small pop, or hides it. Does nothing if it is already in that state. */
	void ShowPanel(UWidget* Panel, bool bShow, ESlateVisibility ShownAs);

	/**
	 * Liquid press-and-drag: lift and glow on press, stretch and lean toward the finger while dragging,
	 * wobble back on release. A touch pad on top takes the input and fires the button's click
	 * when the finger lifts over it. Only for screens without scrolling (the AR page).
	 * Inset draws it smaller than its touch area. Visual is what moves; it is usually the button itself or a glass panel holding it.
	 */
	UWidget* MakeLiquid(UWidget* Visual, UButton* ClickTarget, const FMargin& Inset = FMargin(0.f));

	/** Spring-driven render transform. Scale 1 and offset 0 is rest. */
	void SetSpringTarget(UWidget* Widget, const FVector2D& Scale, const FVector2D& Offset = FVector2D::ZeroVector);
	/** Adds velocity to a spring's scale, for a jelly pop on release. */
	void KickSpring(UWidget* Widget, const FVector2D& ScaleVelocity);
	/** Changes how a widget's spring feels. Damping near 2 * sqrt(Stiffness) removes the rebound. */
	void SetSpringFeel(UWidget* Widget, float Stiffness, float Damping);
	/** Jumps straight to a state with no animation (first layout). */
	void SnapSpring(UWidget* Widget, const FVector2D& Scale, const FVector2D& Offset);
	/** Progress as a row of short bars, the first Done of them filled. */
	UWidget* MakeTicks(int32 Done, int32 Total, const FLinearColor& Fill, const FLinearColor& Rest);
	/** Thin line between rows. */
	UWidget* MakeLine();
	/**
	 * Adds a lens above everything Layers holds so far. It shows nothing until UpdateLensTop gives it a lifted lens.
	 * Empty where the device cannot bend the picture; the bar's own lens then does all the work.
	 */
	FTldmLensTop MakeLensTop(UOverlay* Layers, bool bDarkTone);
	/** For a bar made with MakeLiquidGlass or MakePageGlass: the lens then follows the bar's lens by itself. */
	void AddLensTop(UWidget* Bar);
	/** Shows the bar's lens with the top one while it is lifted. Tint is the colour of the lifted lens. */
	void UpdateLensTop(FTldmLensTop& Top, FTldmGlassPiece& Bar, const FLinearColor& Tint);
	/**
	 * Segmented control: equal-width options in one bar of glass. The filled option lifts into a lens under the finger,
	 * can be dragged, and OnSelect is called once, when it has arrived at the new option.
	 */
	UWidget* MakeSegmented(const TArray<FString>& Icons, const TArray<FString>& Labels, int32 Selected, TFunction<void(int32)> OnSelect);
	/**
	 * Slider from 0 to 1 with a title and the value in percent. A tap or a sideways drag sets it;
	 * a finger that moves up or down scrolls the page. OnChange also gets true once, when the finger lifts.
	 */
	UWidget* MakeSlider(const FString& Title, float Value, TFunction<void(float, bool)> OnChange);
	/** A row with a switch at its end. The whole row takes the tap. */
	UWidget* MakeSwitchRow(const FString& Title, bool bOn, TFunction<void(bool)> OnChange);

	UPROPERTY()
	TObjectPtr<ATldmPlayerController> AppController;

	UPROPERTY()
	TArray<TObjectPtr<UTldmClickProxy>> Proxies;

private:
	FTldmSpringState& FindOrAddSpring(UWidget* Widget);
	void TickSprings(float DeltaTime);
	void TickGlass(float DeltaTime);
	/** Follows the finger on held buttons. Runs before the springs, which move the buttons. */
	void TickElastic(float DeltaTime);
	/** Lets go of an elastic widget: back to rest with a small wobble, as jelly would. */
	void ReleaseElastic(UWidget* Visual, const FVector2D& Size);
	void TickSegmented(float DeltaTime);
	void TickScrollEdges();
	UWidget* BuildGlass(UWidget* Content, float Radius, const FMargin& InPadding, ETldmGlassKind Kind, bool bDarkTone, const FLinearColor& Tint);
	void ApplyTransition(float Alpha);
	void ApplyPush(float Offset);
	void EndPush();
	float GetPageWidth() const;

	TArray<FTldmSpringState> Springs;
	TArray<FTldmElastic> Elastics;
	/**
	 * Every glass blur. The blur's corner radius is applied in screen pixels, not layout units, so it is
	 * scaled by the widget's DPI scale each frame; pills also follow their real height.
	 */
	TArray<FTldmGlassBlur> GlassBlurs;
	TArray<FTldmGlassPiece> GlassPieces;
	bool bNewGlass = false;        // glass was built since the last tick
	TArray<TWeakObjectPtr<UTextBlock>> NewTexts;   // wrapped text that has no line breaks yet
	TArray<TWeakObjectPtr<UTextBlock>> FixedTexts; // text whose line breaks LayOutNewGlass has set for one frame
	/** Gives a panel that was rebuilt in this tick its sizes and line breaks now. Slate would have them one frame late. */
	void LayOutNewGlass();
	TArray<TSharedPtr<FTldmSegmented>> SegmentedControls;
	void TickSliders(float DeltaTime);
	TArray<FTldmLensTop> LensTops;
	TArray<TSharedRef<FTldmSliderKnob>> SliderKnobs;
	TArray<FTldmScrollEdges> ScrollEdges;
	FLinearColor PageColor = FLinearColor(0.f, 0.f, 0.f, 0.f); // set by MakePageColumn
	UPROPERTY() TObjectPtr<UWidget> EdgeShadow;

	ETldmTransition ActiveTransition = ETldmTransition::None;
	float TransitionTime = -1.f;   // < 0 means no transition running
	bool bExiting = false;

	float PushStart = 0.f;
	float PushOffset = 0.f;                    // where this page is in the row, 0 when it fills the screen
	float PartnerSide = 0.f;                   // where the partner lies, measured from this page
	TWeakObjectPtr<UTldmScreen> PushPartner;   // the page this one takes along
	TWeakObjectPtr<UTldmScreen> PushDriver;    // the page that takes this one along
};
