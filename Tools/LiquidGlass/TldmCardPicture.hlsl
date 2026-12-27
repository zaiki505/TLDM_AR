// A picture that fills a whole card with round corners.
// make_glass_material.py puts this text into a Custom node of /Game/UI/Materials/M_TldmCardPicture.
//
// Inputs
//   UV     0..1 over the card on screen
//   Tex    the square picture (texture parameter "Picture"). Its outermost pixels are plain background.
//   Place  size of the picture, height of its middle from the top, corner radius; all as a share of the card's height
// Output: linear colour, alpha.

float2 Step = max(float2(length(float2(ddx(UV.x), ddy(UV.x))), length(float2(ddx(UV.y), ddy(UV.y)))), 1e-6);
float Wide = Step.y / Step.x;                       // width of the card as a share of its height
float2 P = float2((UV.x - 0.5) * Wide, UV.y);       // in shares of the height
float2 At = (P - float2(0.0, Place.y)) / Place.x + 0.5;

// Past the picture's edge its background simply goes on.
float3 Colour = Texture2DSampleLevel(Tex, TexSampler, clamp(At, 0.004, 0.996), 0).rgb;

float2 Q = abs(P - float2(0.0, 0.5)) - (float2(0.5 * Wide, 0.5) - Place.z);
float Outside = length(max(Q, 0.0)) + min(max(Q.x, Q.y), 0.0) - Place.z;
return float4(Colour, saturate(0.5 - Outside / Step.y));
