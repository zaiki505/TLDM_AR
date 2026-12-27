// Paint of a vehicle. Inputs: D (rgb colour, a camouflage pattern), M (b primary skin area, a secondary skin area),
// Primary and Secondary skin colours, Camo 0 to 1.
float3 pattern = lerp(Primary, Secondary, D.a);
float3 first = lerp(Primary, pattern, Camo);
float3 second = lerp(Secondary, pattern, Camo);
float3 tint = lerp(float3(1, 1, 1), first, M.b);
tint = lerp(tint, second, M.a);
return D.rgb * tint;
