#pragma once

#include "CoreMinimal.h"

/**
 * App palette with a light and a dark theme.
 *
 * Colours are named by role, not by hue, so a theme switch only has to change this file:
 *   Bone / Paper / Line     page background, card surface, hairlines
 *   Heading / Ink / Muted   strong text, body text, secondary text
 *   Navy / NavySoft         brand surfaces (hero cards, pictures). Stay dark in both themes.
 *   Brass / BrassDark       accent fill / accent text
 *   BrassTint               soft accent background behind icons and the active tab
 *   Glass                   translucent AR HUD panels (same in both themes)
 *   GlassTint / Rim / Shine frosted glass layers for floating UI (tab bar, AR controls), per theme
 *   GlassPill               the active tab highlight inside the glass tab bar
 *   Cyan / Amber / Danger   status: valid, searching, error
 *
 * FLinearColor(FColor) converts from sRGB, so values match a design tool's hex codes.
 */
namespace TldmColors
{
	inline bool& DarkModeFlag()
	{
		static bool bDark = false;
		return bDark;
	}
	inline bool IsDark() { return DarkModeFlag(); }
	inline void SetDark(bool bDark) { DarkModeFlag() = bDark; }

	inline FLinearColor Pick(const FColor& Light, const FColor& Dark) { return FLinearColor(IsDark() ? Dark : Light); }

	inline FLinearColor Bone()      { return Pick(FColor(242, 237, 227), FColor(14, 18, 26)); }
	inline FLinearColor Paper()     { return Pick(FColor(251, 248, 242), FColor(27, 33, 45)); }
	inline FLinearColor Line()      { return Pick(FColor(222, 214, 200), FColor(50, 58, 74)); }
	inline FLinearColor Heading()   { return Pick(FColor(16, 33, 61), FColor(238, 241, 247)); }
	inline FLinearColor Ink()       { return Pick(FColor(33, 37, 44), FColor(214, 219, 228)); }
	inline FLinearColor Muted()     { return Pick(FColor(104, 106, 112), FColor(152, 160, 174)); }
	inline FLinearColor Navy()      { return Pick(FColor(16, 33, 61), FColor(32, 54, 94)); }
	inline FLinearColor NavySoft()  { return Pick(FColor(41, 63, 99), FColor(48, 74, 116)); }
	inline FLinearColor Brass()     { return FLinearColor(FColor(176, 141, 87)); }
	inline FLinearColor BrassDark() { return Pick(FColor(138, 106, 58), FColor(214, 178, 116)); }
	/** Brass words on dark glass. The fill colour is too dim there. */
	inline FLinearColor BrassOnGlass() { return FLinearColor(FColor(222, 190, 134)); }
	inline FLinearColor BrassTint() { return Pick(FColor(236, 226, 206), FColor(60, 52, 38)); }
	inline FLinearColor Cyan()      { return FLinearColor(FColor(64, 214, 230)); }
	inline FLinearColor Amber()     { return FLinearColor(FColor(244, 166, 58)); }
	inline FLinearColor Danger()    { return FLinearColor(FColor(226, 88, 76)); }
	/** Text on cyan or brass chips: always dark, whatever the theme. */
	inline FLinearColor OnAccent()  { return FLinearColor(FColor(16, 33, 61)); }
	inline FLinearColor White(float A = 1.f) { return FLinearColor(1.f, 1.f, 1.f, A); }
	inline FLinearColor Clear()     { return FLinearColor(0.f, 0.f, 0.f, 0.f); }
	/**
	 * Frosted glass. Dark tone is for panels over the camera or 3D scene (AR page), where the
	 * background is busy and white text must stay readable in both themes.
	 */
	inline FLinearColor GlassTint(bool bDarkTone = false)
	{
		if (bDarkTone) { return FLinearColor(FColor(12, 18, 28, 112)); }
		return Pick(FColor(252, 250, 246, 158), FColor(28, 34, 48, 150));
	}
	/** Thin outline. Dark on light glass so the edge shows against a pale page. */
	inline FLinearColor GlassRim(bool bDarkTone = false)
	{
		if (bDarkTone) { return FLinearColor(FColor(255, 255, 255, 46)); }
		return Pick(FColor(16, 33, 61, 26), FColor(255, 255, 255, 36));
	}
	/** Specular line along the top edge: the cue that sells "glass" without real refraction. */
	inline FLinearColor GlassShine(bool bDarkTone = false)
	{
		if (bDarkTone) { return FLinearColor(FColor(255, 255, 255, 84)); }
		return Pick(FColor(255, 255, 255, 230), FColor(255, 255, 255, 60));
	}
	inline FLinearColor GlassPill() { return Pick(FColor(16, 33, 61, 30), FColor(255, 255, 255, 38)); }

	inline FLinearColor Glass(float A = 0.72f)
	{
		FLinearColor C(FColor(18, 24, 34));
		C.A = A;
		return C;
	}
}
