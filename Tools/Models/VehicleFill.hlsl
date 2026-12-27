// Soft daylight from all sides. The app has a single directional light and no sky light,
// so without this every side that faces away from the light is black.
// Inputs: Base, Rough, Metal, N (world normal), V (camera vector), Strength.
float3 skyLight = float3(0.50, 0.56, 0.64);
float3 groundLight = float3(0.21, 0.20, 0.19);
float3 fill = lerp(groundLight, skyLight, saturate(N.z * 0.5 + 0.5)) * Base * (1 - Metal * 0.8);

float3 R = reflect(-V, N);
float3 seen = lerp(float3(0.16, 0.16, 0.17), float3(0.72, 0.82, 0.95), smoothstep(-0.15, 0.55, R.z));
float3 f0 = lerp(float3(0.04, 0.04, 0.04), Base, Metal);
float edge = pow(1 - saturate(dot(N, V)), 5);
float3 mirror = seen * (f0 + (1 - f0) * edge * 0.6) * saturate(1.05 - Rough);
return (fill + mirror) * Strength;
