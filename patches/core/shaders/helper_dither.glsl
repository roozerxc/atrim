////////////////////////////////////////////////////////
// Dither helper
//
// Light and fog are accumulated in 8 bit targets, which shows as visible
// steps (banding) in dark, smooth gradients. Adding less than half a step of
// noise per pixel before the value is written turns the steps into fine
// noise. The noise is interleaved gradient noise (Jimenez 2014), which only
// needs fract and multiplications, so it stays stable on 24 bit float
// hardware where sin() based hashes break up into patterns.
////////////////////////////////////////////////////////

//Noise in the -0.5 - 0.5 range, fixed per screen pixel
float DitherNoise(vec2 avScreenPos)
{
    return fract(52.9829189 * fract(dot(avScreenPos, vec2(0.06711056, 0.00583715)))) - 0.5;
}

//Up to half an 8 bit step of noise. Black stays black after rounding.
vec3 DitherColor(vec3 avColor, vec2 avScreenPos)
{
    return avColor + vec3(DitherNoise(avScreenPos) * (1.0 / 255.0));
}

float DitherValue(float afValue, vec2 avScreenPos)
{
    return afValue + DitherNoise(avScreenPos) * (1.0 / 255.0);
}
