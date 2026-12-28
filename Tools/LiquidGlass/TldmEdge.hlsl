// Progressive blur where scrolling content is cut off: sharp at first, softer towards the cut, and page colour at it.
// make_glass_material.py puts this text into a Custom node of /Game/UI/Materials/M_TldmEdge.
//
// Inputs (filled by UTldmScreen::TickScrollEdges)
//   UV     0..1 over the strip
//   Tex    Slate post buffer 0: the page as drawn so far, in display (sRGB) values
//   Edge   side of the cut (-1 top, +1 bottom), strip height, screen pixels per layout unit, blur on 0/1
//   Flat   page colour; alpha is the share of the strip in use, so the blur can start as a thin band at the cut
// Output: linear colour, alpha.

struct FEdge
{
	float3 ToLinear(float3 C)
	{
		C = saturate(C);
		return lerp(C / 12.92, pow((C + 0.055) / 1.055, 2.4), step(0.04045, C));
	}
};
FEdge E;

float Away = Edge.x > 0.0 ? 1.0 - UV.y : UV.y;   // distance to the cut, as a share of the strip
float T = 1.0 - Away / max(Flat.a, 0.01);        // 0 where the band begins, 1 at the cut
if (T <= 0.0)
{
	return float4(0.0, 0.0, 0.0, 0.0);
}
if (Edge.w < 0.5)
{
	return float4(E.ToLinear(Flat.rgb), smoothstep(0.0, 1.0, T));
}

float TexW, TexH;
Tex.GetDimensions(TexW, TexH);
float2 InvTex = 1.0 / max(float2(TexW, TexH), 1.0);
float2 Here = Parameters.SvPosition.xy;
float Room = max(Away * Edge.y * Edge.z - 1.0, 0.0);   // pixels left before the cut
float Radius = 30.0 * Flat.a * Edge.z * T * sqrt(T);
float Turn = frac(52.9829189 * frac(dot(floor(Here), float2(0.06711056, 0.00583715)))) * 6.2831853;

float3 Page = 0.0;
float Weight = 0.0;
const int Taps = 24;
for (int i = 0; i < Taps; ++i)
{
	float R = sqrt((i + 0.5) / Taps);
	float A = i * 2.39996323 + Turn;
	float W = exp(-1.5 * R * R);
	float2 Off = float2(cos(A), sin(A)) * R * Radius;
	Off.y = Edge.x * min(Off.y * Edge.x, Room);   // never past the cut, where the header or a button is
	Page += Texture2DSampleLevel(Tex, TexSampler, (Here + Off) * InvTex, 0).rgb * W;
	Weight += W;
}
Page = lerp(Page / Weight, Flat.rgb, smoothstep(0.25, 1.0, T));
return float4(E.ToLinear(Page), saturate(T * 6.0));
