#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

class UImage;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UWidget;

/** One value on a spring, described the way designers do: response in seconds and damping ratio. */
struct FTldmGlassSpring
{
	float Value = 0.f;
	float Velocity = 0.f;
	float Target = 0.f;

	void Snap(float To) { Value = Target = To; Velocity = 0.f; }
	void Step(float Response, float DampingRatio, float DeltaTime);
};

/** How a piece of glass is drawn. */
enum class ETldmGlassKind : uint8
{
	Control,  // bars and round buttons: soft blur, light tint
	Panel,    // text panels: the same glass with a stronger tint, so words stay readable
	Inset     // buttons that sit on a panel: tint, rim and touch light only. Glass inside glass turns muddy.
};

/** What one image draws of a bar with a lens. */
enum class ETldmLensPart : uint8
{
	Both,
	Lens,  // only the lens, above the words of the bar, so it bends them too
	Bar    // only the glass and its resting pill, while another image draws the lens
};

/**
 * One piece of glass on a screen (see UTldmScreen::MakeLiquidGlass). The screen pushes these values into the
 * material M_TldmGlass every frame. Sizes are layout units, positions are measured from the middle of the glass.
 */
struct FTldmGlassPiece
{
	TWeakObjectPtr<UWidget> Root;
	TWeakObjectPtr<UImage> Image;
	TWeakObjectPtr<UMaterialInstanceDynamic> Material;
	float Radius = -1.f;                    // < 0 means pill
	bool bDark = false;
	ETldmGlassKind Kind = ETldmGlassKind::Control;
	FLinearColor Tint = FLinearColor(0.f, 0.f, 0.f, 0.f);  // alpha is the strength
	FLinearColor Page = FLinearColor(0.f, 0.f, 0.f, 0.f);  // alpha 1: glass on a plain page of this colour
	FTldmGlassSpring Glow;
	FVector2D Touch = FVector2D::ZeroVector;

	// Selected pill or lens (tab bars only)
	FVector4 Lens = FVector4(0.f, 0.f, 0.f, 0.f);          // centre x, y, half width, half height
	float LensLift = 0.f;
	float LensCorner = 0.f;                                // corner radius of the pill, 0 means fully round
	float LensZoom = 0.f;                                  // how much the lens enlarges what is under it, 0..1
	ETldmLensPart LensPart = ETldmLensPart::Both;
	float LensRest = 0.f;                                  // strength of the pill at rest
	FLinearColor LensTint = FLinearColor(0.f, 0.f, 0.f, 0.f);

	// Free shape, for glass that moves inside a larger image (the hotspot card)
	bool bFreeShape = false;
	FVector4 Shape = FVector4(0.f, 0.f, 0.f, 0.f);         // centre x, y, half width, half height
	FVector4 Drop = FVector4(0.f, 0.f, 0.f, 0.f);          // second blob: centre x, y, radius, how softly it joins

	// Several shapes that flow into each other (the AR tools): centre x, y, half width, half height. Shape is then the box around them.
	static constexpr int32 MaxBlobs = 6;
	TArray<FVector4> Blobs;
	float BlobSoft = 0.f;                                  // how far apart they still reach for each other

	FVector2D FirstSize = FVector2D::ZeroVector;           // its size in the first frame, before Slate has laid it out

	/** ScreenScale is the scale of the screen's layout, for a piece that has only its FirstSize yet. */
	void PushToMaterial(float ScreenScale = 0.f);
};

/**
 * The moving selection of a tab bar. At rest it is a quiet pill. Under a finger it lifts into a clear lens,
 * follows the finger, and lowers when it has arrived at its tab. Used by the navigation bar and the AR level switch.
 */
struct FTldmGlassLens
{
	int32 Count = 1;
	float Grow = 1.f;             // how far the lifted lens outgrows its pill; less for low bars
	float Width = 0.f;            // bar width
	int32 Index = 0;
	bool bPressed = false;
	bool bDragging = false;
	FTldmGlassSpring X;
	FTldmGlassSpring Lift;
	FTldmGlassSpring Squash;
	FTldmGlassSpring Glow;
	FVector2D Touch = FVector2D::ZeroVector;

	/** Centre of a tab, measured from the middle of the bar. */
	float TabCentre(int32 Tab) const { return Width * ((Tab + 0.5f) / Count - 0.5f); }
	int32 TabAt(const FVector2D& Local, const FVector2D& Size) const;
	void SetWidth(float NewWidth);
	void Select(int32 Tab);
	void Press(const FVector2D& Local, const FVector2D& Size);
	void Move(const FVector2D& Local, const FVector2D& Size);
	/** Returns the tab under the finger. */
	int32 Release(const FVector2D& Local, const FVector2D& Size);
	/** Drops the touch and goes back to a tab, for a finger that turns out to be scrolling. */
	void Cancel(int32 Tab);
	void Tick(float DeltaTime);
	/** Lens rectangle for a bar of this height. Insets are the pill's gap to its tab at rest. */
	FVector4 GetRect(float BarHeight, float InsetX, float InsetY) const;

private:
	bool bPlaced = false;
	float PressX = 0.f;
	float SinceLift = 0.f;
};

namespace TldmGlass
{
	/** Layout units per design point. The design guide's tab bar is 62 points high, ours is 132 units. */
	constexpr float UnitsPerPoint = 132.f / 62.f;
	/** Room around a piece of glass for its shadow and for a lifted lens. */
	constexpr float Margin = 60.f;

	/** A material from Content/UI/Materials. */
	UMaterialInterface* LoadMaterial(const TCHAR* Name = TEXT("M_TldmGlass"));
	/** The materials mix colours in display (sRGB) values, as the captured picture does. */
	FLinearColor ToDisplay(const FLinearColor& Color);
	/** True when this device and project can bend the picture behind a widget. */
	bool CanBend();
	/** How a bar leans toward the finger: longer along the pull, thinner across it, as a drop would. */
	void Lean(const FVector2D& Local, const FVector2D& Size, FVector2D& OutScale, FVector2D& OutOffset);
	/**
	 * How a held button gives way: it lifts (a large card sinks a little instead), and a pull stretches it like a
	 * drop, longer along the pull and thinner across it, while its far side stays behind. Pull runs from the point
	 * where the finger went down.
	 */
	void Stretch(const FVector2D& Pull, const FVector2D& Size, FVector2D& OutScale, FVector2D& OutOffset);
}
