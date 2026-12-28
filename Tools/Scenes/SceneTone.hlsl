// The colours of the pictures are the colours that should show on the screen. The main view brightens an unlit
// colour and bends it through the film curve, so this is that curve turned round (measured on the PC: within a few % in
// the middle of the view, darker toward its edges).
// Inputs: Base, Gain.
float3 x = clamp(Base * Gain, 0.0, 0.93);
float3 x4 = x * x * x * x;
return 1.06 * x * (0.353 + 0.0277 / (x + 0.0158) + 0.4906 * x * x * x + 1.5409 * x4 * x4);
