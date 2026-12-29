// Liquid glass for the whole app. One pass draws the shadow, the glass and, on tab bars, the lens.
// make_glass_material.py puts this text into a Custom node of /Game/UI/Materials/M_TldmGlass.
// Edit here, then run the script again. Sizes and strengths follow UiUi (MIT, github.com/ktiays/UiUi).
//
// Inputs (sizes in layout units, positions from the middle of the image; filled by FTldmGlassPiece)
//   UV        0..1 over the image
//   Tex       Slate post buffer 0: the finished picture behind the glass, in display (sRGB) values
//   Quad      image width, image height, screen pixels per layout unit, theme (0 light, 1 dark, +2 inset)
//   Shape     glass centre x, y, half width, half height
//   Look      corner radius, layout units per design point, extra tint for text panels 0..1, selected pill strength
//   Tint      colour of the glass, alpha is the strength. At 1 it is plain paint in exactly this colour.
//   Lens      centre x, centre y, half width, half height (half width 0 means no lens)
//   LensMore  corner radius of the lens (0 means fully round), magnification of the lens 0..1,
//             what to draw: 0 glass and lens, 1 only the lens, 2 only the glass with its resting pill; softness of the blobs.
//             A lens that is drawn alone lies above the words and bends them too (see UTldmScreen::MakeLensTop).
//   LensTint  colour of the selected pill, alpha is the strength
//   State     lens lift 0..1, touch glow 0..1, touch x, touch y
//   Drop      second blob that flows into the glass: centre x, y, radius (0 means none), how softly it joins
//   Blob0..5  several rounded shapes that flow into each other (the AR tools): centre x, y, half width, half height.
//             Used when Blob0 has a width. Shape is then the box around all of them, and LensMore.w how softly they join.
//             A blob without a width is left out.
//   Flat      colour of the page behind the glass; alpha 1 uses it instead of the captured picture.
//             For glass on a plain page: blurring and bending one colour gives that colour back.
// Output: linear colour, alpha.

struct FGlass
{
	// Distance to a rounded box, negative inside. Normal points outward.
	float Box(float2 P, float2 Half, float R, out float2 N)
	{
		float2 Side = float2(P.x < 0.0 ? -1.0 : 1.0, P.y < 0.0 ? -1.0 : 1.0);
		float2 Q = abs(P) - (Half - R);
		float2 Out = max(Q, 0.0);
		float L = length(Out);
		N = Side * (L > 1e-4 ? Out / max(L, 1e-4) : (Q.x > Q.y ? float2(1.0, 0.0) : float2(0.0, 1.0)));
		return L + min(max(Q.x, Q.y), 0.0) - R;
	}
	// Joins two shapes in one outline with a smooth neck. K is how far apart they still reach for each other.
	// Necks: 0 lets shapes that lie on each other swell too, 1 fills only the gap between shapes that face each other.
	void Join(inout float D, inout float2 N, float D2, float2 N2, float K, float Necks)
	{
		float H = max(K - abs(D - D2), 0.0) / K;
		float Swell = lerp(1.0, saturate(1.0 - dot(N, N2)), Necks);
		float Share = saturate(0.5 + 0.5 * (D - D2) / K);
		N = normalize(lerp(N, N2, Share) + 1e-5);
		D = min(D, D2) - H * H * K * 0.25 * Swell;
	}
	float Blobs(float2 P, float4 B[6], float K, out float2 N)
	{
		float D = 1e4;
		N = float2(0.0, 1.0);
		for (int i = 0; i < 6; ++i)
		{
			if (B[i].z > 0.5)
			{
				float2 BN;
				float BD = Box(P - B[i].xy, B[i].zw, min(B[i].z, B[i].w), BN);
				Join(D, N, BD, BN, max(K, 0.01), 1.0);
			}
		}
		return D;
	}
	float Luma(float3 C)
	{
		return dot(C, float3(0.2126, 0.7152, 0.0722));
	}
	float3 Saturate(float3 C, float S)
	{
		return lerp(Luma(C).xxx, C, S);
	}
	// A colour that keeps the light and dark of what is under it, so it reads as tinted glass and not as paint.
	// It never gets darker than the colour itself: the navy words on a gold button must stay readable on the dark pages.
	float3 Colour(float3 Under, float3 C, float Amount)
	{
		return lerp(Under, C * lerp(clamp(0.62 + 0.75 * Luma(Under), 1.0, 1.15), 1.0, smoothstep(0.9, 1.0, Amount)), Amount);
	}
	// Dims a colour to a limit without changing its hue. A limit per channel turns blue water green.
	float3 Hold(float3 C, float Limit)
	{
		return C * min(1.0, Limit / max(max(C.r, max(C.g, C.b)), 1e-3));
	}
	// How far the rim bends the page: nothing at Depth inside, Distance at the edge.
	float Bend(float Inside, float Depth, float Distance)
	{
		float X = saturate(1.0 - Inside / max(Depth, 0.01));
		return Distance * (1.0 - sqrt(saturate(1.0 - X * X)));
	}
	// Two highlights facing each other, so the rim is not an even white border.
	float Rim(float2 N, float Inside, float Point)
	{
		float Facing = smoothstep(0.25, 1.0, abs(dot(N, normalize(float2(-0.45, -0.9)))));
		float Line = 1.0 - smoothstep(0.5 * Point, 1.5 * Point, Inside);
		float Soft = exp(-Inside / (2.5 * Point)) * 0.35;
		return Facing * (Line + Soft) * 0.5;
	}
	float3 ToLinear(float3 C)
	{
		C = saturate(C);
		return lerp(C / 12.92, pow((C + 0.055) / 1.055, 2.4), step(0.04045, C));
	}
};
FGlass G;

float PxPerUnit = Quad.z;
float2 P = (UV - 0.5) * Quad.xy;
float Inset = step(1.5, Quad.w);
float Dark = Quad.w - 2.0 * Inset;
float Point = Look.y;
float Dense = Look.z;
float Edge = 0.75 / max(PxPerUnit, 0.01);   // anti-aliasing width in layout units
float2 Here = Parameters.SvPosition.xy;

float2 N;
float D = G.Box(P - Shape.xy, Shape.zw, Look.x, N);
bool Many = Blob0.z > 0.5;
float4 B[6] = { Blob0, Blob1, Blob2, Blob3, Blob4, Blob5 };
if (Many)
{
	if (D > 30.0 * Point + LensMore.w)
	{
		return float4(0.0, 0.0, 0.0, 0.0);
	}
	D = G.Blobs(P, B, LensMore.w, N);
}
if (Drop.z > 0.5)
{
	// Two blobs in one outline, joined by a smooth neck.
	float2 ToDrop = P - Drop.xy;
	G.Join(D, N, length(ToDrop) - Drop.z, ToDrop / max(length(ToDrop), 1e-4), max(Drop.w, 0.01), Many ? 1.0 : 0.0);
}

float2 LN = float2(0.0, 1.0);
float LD = 1e4;
if (Lens.z > 0.5)
{
	float LensRound = min(Lens.z, Lens.w);
	if (LensMore.x > 0.5)
	{
		LensRound = lerp(min(LensMore.x, LensRound), LensRound, saturate(State.x) * 0.5); // rounder while it is lifted
	}
	LD = G.Box(P - Lens.xy, Lens.zw, LensRound, LN);
}

// Far outside: nothing to draw. This keeps the large image of the hotspot card cheap.
if (min(D, LD) > 30.0 * Point)
{
	return float4(0.0, 0.0, 0.0, 0.0);
}

float Cover = 1.0 - smoothstep(-Edge, Edge, D);
float LensCover = 1.0 - smoothstep(-Edge, Edge, LD);
float Lift = saturate(State.x);
float Alone = step(0.5, LensMore.z) * step(LensMore.z, 1.5);
Cover *= 1.0 - Alone;
float Deep = max(-D, 0.0);
float Short = min(Shape.z, Shape.w);
float Glow = State.y * exp(-dot(P - State.zw, P - State.zw) / max(min(Short * Short, 6000.0) * 1.4, 1.0));

// Buttons on a panel: no picture behind them, only tint, rim and touch light.
if (Inset > 0.5)
{
	float3 Base = Tint.a > 0.0 ? Tint.rgb : lerp(float3(0.063, 0.129, 0.239), 1.0, Dark);
	float A = Tint.a > 0.0 ? Tint.a : 0.14;
	float Light = G.Rim(N, Deep, Point) * 0.55 + Glow * 0.22;
	float Sum = saturate(A + Light);
	return float4(G.ToLinear(lerp(Base, 1.0, saturate(Light / max(Sum, 1e-3)))), Sum * Cover);
}

float TexW, TexH;
Tex.GetDimensions(TexW, TexH);
float2 InvTex = 1.0 / max(float2(TexW, TexH), 1.0);

// 1. Page behind the glass: blurred and bent at the rim.
float Offset = G.Bend(Deep, min(min(Short * 0.5, 20.0 * Point), Look.x), min(min(Short, 60.0 * Point), Look.x * 2.0));
float2 Centre = Here - N * Offset * PxPerUnit;
float Radius = 5.0 * Point * PxPerUnit;
float3 Page = 0.0;
float Weight = 0.0;
// The pattern turns from pixel to pixel. A fixed one prints ghost copies of the text behind the bar.
float Turn = frac(52.9829189 * frac(dot(floor(Here), float2(0.06711056, 0.00583715)))) * 6.2831853;
const int Taps = Flat.a > 0.5 || Alone > 0.5 ? 0 : 32;
for (int i = 0; i < Taps; ++i)
{
	float R = sqrt((i + 0.5) / Taps);
	float A = i * 2.39996323 + Turn;
	float W = exp(-1.5 * R * R);
	float2 At = (Centre + float2(cos(A), sin(A)) * R * Radius * 1.6) * InvTex;
	Page += Texture2DSampleLevel(Tex, TexSampler, At, 0).rgb * W;
	Weight += W;
}
Page = Flat.a > 0.5 ? Flat.rgb : Page / max(Weight, 1e-4);

// 2. Face. Light glass lifts dark pages and dark glass holds bright pages down, so words stay readable.
//    Text panels go further in the same direction.
float3 LightFace = lerp(lerp(0.5, 1.03, G.Saturate(Page, 1.2)), 1.0, lerp(0.25, 0.6, Dense));
float3 DarkFace = G.Hold(lerp(0.09, 0.85, G.Saturate(Page, 1.3)), 0.36);
DarkFace = G.Hold(lerp(DarkFace, float3(0.051, 0.114, 0.212), lerp(0.45, 0.72, Dense)), lerp(0.36, 0.30, Dense)); // the app's navy
float3 Face = lerp(min(LightFace, 0.96), DarkFace, Dark);
Face = G.Colour(Face, Tint.rgb, Tint.a);

// 3. Touch light and rim.
Face += Glow * lerp(0.10, 0.14, Dark);
Face += G.Rim(N, Deep, Point) * lerp(0.8, 0.45, Dark);

// A white rim is lost on a pale page, so the edge gets a thin shade there.
Face -= step(0.5, Flat.a) * (1.0 - Dark) * 0.09 * (1.0 - smoothstep(0.5 * Point, 1.5 * Point, Deep));

// 4. Selected pill at rest: a quiet tint, or the brand colour. It fades as the lens lifts.
float3 PillInk = lerp(float3(0.063, 0.129, 0.239), 1.0, Dark);
Face = lerp(Face, PillInk, LensCover * Look.w * (1.0 - Lift));
Face = G.Colour(Face, LensTint.rgb, LensCover * LensTint.a * (1.0 - Lift));

// 5. Lens while touched: the page again, sharp, bent at the lens rim, colours slightly split there.
float3 Colour = Face;
// A lens that is drawn alone never fades. At a lift of 0 it shows exactly what is under it, so it grows out of the pill.
float LensAlpha = LensMore.z > 1.5 ? 0.0 : LensCover * lerp(Lift, 1.0, Alone);
float Shown = lerp(1.0, Lift, Alone);
if (Lift > 0.001 && Lens.z > 0.5 && LensMore.z < 1.5)
{
	float M = 2.0 * Lens.w;
	float Inside = max(-LD, 0.0);
	// Strong at the round ends, where words and tracks slide in. Less above and below, or the edge mirrors the words.
	float LensBend = G.Bend(Inside, 0.22 * M, lerp(0.30, 0.13 + 0.17 * LN.x * LN.x, Alone) * M) * Lift;
	float Split = LensBend * 0.10 * LN.x * LN.x;   // round ends only: on the flat edges it shows as coloured dashes
	float2 Seen = Here - (P - Lens.xy) * LensMore.y * Lift * PxPerUnit;
	float3 Clear = Flat.rgb;
	if (Flat.a <= 0.5)
	{
		Clear.r = Texture2DSampleLevel(Tex, TexSampler, (Seen - LN * (LensBend - Split) * PxPerUnit) * InvTex, 0).r;
		Clear.g = Texture2DSampleLevel(Tex, TexSampler, (Seen - LN * LensBend * PxPerUnit) * InvTex, 0).g;
		Clear.b = Texture2DSampleLevel(Tex, TexSampler, (Seen - LN * (LensBend + Split) * PxPerUnit) * InvTex, 0).b;
	}
	// Clear and bent near the rim, calmer in the middle, so page text does not run into the words on top.
	// A lens that is drawn alone has the words under it, so it is clear all over.
	Clear = lerp(Clear, Face, lerp(0.30, 0.78, smoothstep(0.04 * M, 0.30 * M, Inside)) * (1.0 - Alone));
	Clear = G.Colour(Clear, LensTint.rgb, LensTint.a * lerp(0.45, 1.0, Alone) * Shown);
	Clear -= Alone * Shown * (1.0 - Dark) * 0.12 * exp(-Inside / (1.5 * Point)); // a white rim is lost on a pale page
	Clear += G.Rim(LN, Inside, Point) * 0.9 * Shown;
	Face *= 1.0 - exp(-max(LD, 0.0) / (4.0 * Point)) * 0.10 * Lift * (1.0 - LensCover);
	Colour = lerp(Face, Clear, LensAlpha);
}

// 6. Put together. Shadow only outside, because it would look like dirt through the glass.
float2 SN;
float SD = Many ? G.Blobs(P - float2(0.0, 4.0 * Point), B, LensMore.w, SN)
	: G.Box(P - Shape.xy - float2(0.0, 4.0 * Point), Shape.zw, Look.x, SN);
if (Alone > 0.5)
{
	SD = G.Box(P - Lens.xy - float2(0.0, 4.0 * Point), Lens.zw, min(Lens.z, Lens.w), SN);
}
float Shadow = exp(-max(SD, 0.0) / (5.0 * Point)) * lerp(0.10, 0.30, Dark) * lerp(1.0, Lift, Alone);
Shadow *= saturate((min(Quad.x * 0.5 - abs(P.x), Quad.y * 0.5 - abs(P.y))) / (6.0 * Point));

float Solid = max(Cover, LensAlpha);
float Alpha = Solid + (1.0 - Solid) * Shadow;
float3 Straight = G.ToLinear(Colour) * Solid / max(Alpha, 1e-4);
return float4(Straight, Alpha);
