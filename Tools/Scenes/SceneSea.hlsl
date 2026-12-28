// Water. Inputs: A and B (the wave picture at two sizes: rg slope, b height), V (camera vector), Weight (r foam).
float2 slope = (A.rg - 0.5) * 1.1 + (B.rg - 0.5) * 0.9;
float height = A.b * 0.5 + B.b * 0.5;
float3 N = normalize(float3(-slope * 0.32, 1.0));
float facing = saturate(dot(N, V));
float mirror = 0.02 + 0.98 * pow(1.0 - facing, 5.0);
float3 R = reflect(-V, N);
float3 sky = lerp(float3(0.62, 0.76, 0.84), float3(0.17, 0.38, 0.62), saturate(R.z * 1.6));
float3 water = lerp(float3(0.010, 0.070, 0.140), float3(0.030, 0.150, 0.250), saturate(height + slope.x * 0.5));
float3 color = lerp(water, sky, saturate(mirror * 1.25));
float foam = smoothstep(0.42, 0.72, Weight.r * 0.80 + (height - 0.5) * 1.5 * step(0.02, Weight.r));
return lerp(color, float3(0.80, 0.86, 0.88), foam * 0.9);
