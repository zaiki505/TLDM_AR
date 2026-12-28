// Fine surface detail over the baked picture. Inputs: Base, Detail (r grit, g grass, b tree crowns),
// Weight (vertex colour: how much of each), Amount.
return Base * max(0.15, 1.0 + Amount * dot(Detail - 0.5, Weight));
