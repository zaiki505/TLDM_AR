// A picture whose square edge melts into the card behind it: blurred more and more towards the edge, and faded out.
// make_glass_material.py puts this text into a Custom node of /Game/UI/Materials/M_TldmSoftPicture.
//
// Inputs
//   UV     0..1 over the image on screen
//   Tex    the picture (texture parameter "Picture")
//   Soft   width of the soft border, corner radius, largest blur; all as a share of the picture's width
//   Crop   height of the image as a share of its width: only that middle band of the square picture is shown
// Output: linear colour, alpha.

float2 P = (UV - 0.5) * float2(1.0, Crop.x);   // in shares of the width, from the middle
float2 Q = abs(P) - (float2(0.5, 0.5 * Crop.x) - Soft.y);
float Inside = Soft.y - length(max(Q, 0.0)) - min(max(Q.x, Q.y), 0.0);   // distance to the edge
float T = 1.0 - saturate(Inside / max(Soft.x, 1e-3));                    // 0 in the picture, 1 at the edge
float Radius = Soft.z * T * T;
float Turn = frac(52.9829189 * frac(dot(floor(Parameters.SvPosition.xy), float2(0.06711056, 0.00583715)))) * 6.2831853;

float3 Sum = 0.0;
float Weight = 0.0;
const int Taps = 16;
for (int i = 0; i < Taps; ++i)
{
	float R = sqrt((i + 0.5) / Taps);
	float A = i * 2.39996323 + Turn;
	float W = exp(-1.5 * R * R);
	Sum += Texture2DSampleLevel(Tex, TexSampler, saturate(P + 0.5 + float2(cos(A), sin(A)) * R * Radius), 0).rgb * W;
	Weight += W;
}
return float4(Sum / Weight, 1.0 - smoothstep(0.0, 1.0, T));
