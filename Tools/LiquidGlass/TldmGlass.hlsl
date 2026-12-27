// Liquid glass for the bottom navigation bar. One pass draws the shadow, the bar and the lens.
// make_glass_material.py puts this text into a Custom node of /Game/UI/Materials/M_TldmGlass.
// Edit here, then run the script again. Sizes and strengths follow UiUi (MIT, github.com/ktiays/UiUi).
//
// Inputs
//   UV      0..1 over the widget
//   Tex     Slate post buffer 0: the finished picture behind the bar, in display (sRGB) values
//   Quad    widget width, widget height, screen pixels per layout unit, dark theme (0 or 1)
//   Bar     half width, half height, layout units per design point, selected pill strength at rest
//   Lens    centre x, centre y, half width, half height (from the bar centre)
//   State   lens lift 0..1, touch glow 0..1, touch x, touch y
// Output: linear colour, alpha.

struct FGlass
{
	// Distance to a pill, negative inside. Normal points outward.
	float Pill(float2 P, float2 Half, out float2 N)
	{
		float2 Q = float2(sign(P.x) * max(abs(P.x) - max(Half.x - Half.y, 0.0), 0.0), P.y);
		float L = max(length(Q), 1e-4);
		N = Q / L;
		return L - Half.y;
	}
	float3 Saturate(float3 C, float S)
	{
		return lerp(dot(C, float3(0.2126, 0.7152, 0.0722)).xxx, C, S);
	}
	// How far the rim bends the page: nothing at Depth inside, Distance at the edge.
	float Bend(float Inside, float Depth, float Distance)
	{
		float X = saturate(1.0 - Inside / Depth);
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

float TexW, TexH;
Tex.GetDimensions(TexW, TexH);
float2 InvTex = 1.0 / max(float2(TexW, TexH), 1.0);

float2 P = (UV - 0.5) * Quad.xy;
float PxPerUnit = Quad.z;
float Dark = Quad.w;
float Point = Bar.z;
float Edge = 0.75 / max(PxPerUnit, 0.01);   // anti-aliasing width in layout units
float2 Here = Parameters.SvPosition.xy;

float2 N;
float D = G.Pill(P, Bar.xy, N);
float Cover = 1.0 - smoothstep(-Edge, Edge, D);

float2 LN;
float LD = G.Pill(P - Lens.xy, Lens.zw, LN);
float LensCover = 1.0 - smoothstep(-Edge, Edge, LD);
float Lift = saturate(State.x);

// 1. Page behind the bar: blurred and bent at the rim.
float Offset = G.Bend(max(-D, 0.0), min(Bar.y * 0.5, 20.0 * Point), min(Bar.y, 60.0 * Point));
float2 Centre = Here - N * Offset * PxPerUnit;
float Radius = 5.0 * Point * PxPerUnit;
float3 Page = 0.0;
float Weight = 0.0;
// The pattern turns from pixel to pixel. A fixed one prints ghost copies of the text behind the bar.
float Turn = frac(52.9829189 * frac(dot(floor(Here), float2(0.06711056, 0.00583715)))) * 6.2831853;
const int Taps = 32;
for (int i = 0; i < Taps; ++i)
{
	float R = sqrt((i + 0.5) / Taps);
	float A = i * 2.39996323 + Turn;
	float W = exp(-1.5 * R * R);
	float2 At = (Centre + float2(cos(A), sin(A)) * R * Radius * 1.6) * InvTex;
	Page += Texture2DSampleLevel(Tex, TexSampler, At, 0).rgb * W;
	Weight += W;
}
Page /= Weight;

// 2. Face. Light glass lifts dark pages and dark glass holds bright pages down, so words stay readable.
float3 LightFace = lerp(lerp(0.5, 1.03, G.Saturate(Page, 1.2)), 1.0, 0.25);
float3 DarkFace = min(lerp(0.09, 0.85, G.Saturate(Page, 1.3)), 0.36);
float3 Face = lerp(min(LightFace, 0.96), DarkFace, Dark);

// 3. Touch light.
float Glow = State.y * exp(-dot(P - State.zw, P - State.zw) / (Bar.y * Bar.y * 1.4));
Face += Glow * lerp(0.10, 0.14, Dark);
Face += G.Rim(N, max(-D, 0.0), Point) * lerp(0.8, 0.45, Dark);

// 4. Selected pill at rest: a quiet tint. It fades as the lens lifts.
float3 PillInk = lerp(float3(0.063, 0.129, 0.239), 1.0, Dark);
Face = lerp(Face, PillInk, LensCover * Bar.w * (1.0 - Lift));

// 5. Lens while touched: the page again, sharp, bent at the lens rim, colours slightly split there.
float M = 2.0 * Lens.w;
float Inside = max(-LD, 0.0);
float LensBend = G.Bend(Inside, 0.22 * M, 0.30 * M) * Lift;
float Split = LensBend * 0.10 * LN.x * LN.x;   // round ends only: on the flat edges it shows as coloured dashes
float3 Clear;
Clear.r = Texture2DSampleLevel(Tex, TexSampler, (Here - LN * (LensBend - Split) * PxPerUnit) * InvTex, 0).r;
Clear.g = Texture2DSampleLevel(Tex, TexSampler, (Here - LN * LensBend * PxPerUnit) * InvTex, 0).g;
Clear.b = Texture2DSampleLevel(Tex, TexSampler, (Here - LN * (LensBend + Split) * PxPerUnit) * InvTex, 0).b;
// Clear and bent near the rim, calmer in the middle, so page text does not run into the words on top.
Clear = lerp(Clear, Face, lerp(0.30, 0.78, smoothstep(0.04 * M, 0.30 * M, Inside)));
Clear += G.Rim(LN, Inside, Point) * 0.9;
float LensShadow = exp(-max(LD, 0.0) / (4.0 * Point)) * 0.10 * Lift * (1.0 - LensCover);
Face *= 1.0 - LensShadow;

// 6. Put together. Shadow only outside, because it would look like dirt through the glass.
float LensAlpha = LensCover * Lift;
float2 SN;
float SD = G.Pill(P - float2(0.0, 4.0 * Point), Bar.xy, SN);
float Shadow = exp(-max(SD, 0.0) / (5.0 * Point)) * lerp(0.10, 0.30, Dark);
Shadow *= saturate((min(Quad.x * 0.5 - abs(P.x), Quad.y * 0.5 - abs(P.y))) / (6.0 * Point));

float Solid = max(Cover, LensAlpha);
float3 Colour = lerp(Face, Clear, LensAlpha);
float Alpha = Solid + (1.0 - Solid) * Shadow;
float3 Straight = G.ToLinear(Colour) * Solid / max(Alpha, 1e-4);
return float4(Straight, Alpha);
