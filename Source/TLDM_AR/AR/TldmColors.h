#pragma once

#include "CoreMinimal.h"

/**
 * App palette with a light and a dark theme.
 *
 * Colours are named by role, not by hue, so a theme switch only has to change this file:
 *   Page / Plate / Line     page background, fields and plain buttons on it, hairlines and outlines
 *   Ink / Mute / Accent     text, secondary text, gold text (numbers, levels, points)
 *   Strong / OnStrong       filled state of a control on a page (selected option, switch, slider) and the text on it
 *   Brass / OnBrass         the one main action of a screen, and pins, progress and selection over the 3D scene
 *   SkyA, SkyB, SeaTop ...  the scenery behind the vehicle pictures
 *   Glass*                  frosted glass for floating controls, and the text on it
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

	/** 0xRRGGBB, as in a design tool. */
	inline FLinearColor Hex(uint32 Rgb, float Alpha = 1.f)
	{
		FLinearColor Color(FColor((Rgb >> 16) & 255, (Rgb >> 8) & 255, Rgb & 255));
		Color.A = Alpha;
		return Color;
	}
	inline FLinearColor Pick(uint32 Light, uint32 Dark) { return Hex(IsDark() ? Dark : Light); }

	// ---- Pages ---------------------------------------------------------------
	inline FLinearColor Page()     { return Pick(0xDDE4E9, 0x0A1424); }
	inline FLinearColor Plate()    { return Pick(0xEDF1F4, 0x152338); }
	inline FLinearColor Line()     { return Pick(0xB7C2CB, 0x31425C); }
	inline FLinearColor Ink()      { return Pick(0x10213D, 0xEDF1F5); }
	inline FLinearColor Mute()     { return Pick(0x4A596C, 0xA3B1C2); }
	inline FLinearColor Accent()   { return Pick(0x74500F, 0xE3BC72); }
	inline FLinearColor Red()      { return Pick(0xA8322A, 0xF08A7E); }
	inline FLinearColor Strong()   { return Pick(0x10213D, 0xDBA94D); }
	inline FLinearColor OnStrong() { return Pick(0xFFFFFF, 0x10213D); }

	// ---- The same in both themes -----------------------------------------------
	inline FLinearColor Navy()     { return Hex(0x10213D); }
	inline FLinearColor Brass()    { return Hex(0xDBA94D); }
	inline FLinearColor OnBrass()  { return Hex(0x10213D); }
	inline FLinearColor White(float A = 1.f) { return FLinearColor(1.f, 1.f, 1.f, A); }
	inline FLinearColor Clear()    { return FLinearColor(0.f, 0.f, 0.f, 0.f); }

	// ---- Scenery ---------------------------------------------------------------
	inline FLinearColor SkyA()     { return Pick(0xC3D2DD, 0x1B3354); }
	inline FLinearColor SkyB()     { return Pick(0xE6ECF0, 0x3C5878); }
	inline FLinearColor SeaTop()   { return Hex(0x1B4270); }
	inline FLinearColor DeckTop()  { return Hex(0x43525F); }
	inline FLinearColor DeckLow()  { return Hex(0x1B2A3E); }

	// ---- Glass over the 3D scene -------------------------------------------------
	/** Secondary text on dark glass. */
	inline FLinearColor GlassMute() { return Hex(0xC6D2DF); }
	/** Tints for glass buttons. They let some of the light and dark behind the glass through, so it reads as coloured glass and not as paint. */
	inline FLinearColor BrassGlass() { return Hex(0xDBA94D, 0.86f); }
	inline FLinearColor LitGlass()   { return White(0.6f); }
	/** Fill of a button that lies on a dark glass panel. */
	inline FLinearColor GlassButton() { return White(0.13f); }
	inline FLinearColor RightFill() { return Hex(0xE4F3EB); }
	inline FLinearColor RightInk()  { return Hex(0x0F4F36); }
	/** The edge of the driving area, where the vehicle has to turn back. */
	inline FLinearColor Barrier()   { return Hex(0xE8402F); }
	inline FLinearColor WrongLine() { return Hex(0xF0A79E); }

	/** Frosted glass where bending is not possible. The dark tone is for panels over the camera or the 3D scene. */
	inline FLinearColor GlassTint(bool bDarkTone = false)
	{
		if (bDarkTone) { return Hex(0x0D1D36, 0.66f); }
		return IsDark() ? Hex(0x182842, 0.72f) : Hex(0xF6F9FB, 0.72f);
	}
	inline FLinearColor GlassRim(bool bDarkTone = false)
	{
		return bDarkTone || IsDark() ? White(0.18f) : White(0.7f);
	}
	/** The selected tab on glass. */
	inline FLinearColor GlassPill(bool bDarkTone = false) { return bDarkTone || IsDark() ? White(0.2f) : Hex(0x10213D, 0.13f); }
}
