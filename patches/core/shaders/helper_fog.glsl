////////////////////////////////////////////////////////
// Fog helper: exponential and height fog
//
// World fog of type exponential or height (SetFogType). Linear fog (vanilla)
// does not use this.
//
// Fog amount = 1 - exp(-integral of the density along the view ray), counted from
// the fog start distance. The density is avFogExpParams.x at the camera height and
// changes by exp(-falloff * height difference) along the ray, which integrates to
//   density * (exp(-k * s0) - exp(-k * s1)) / k,  k = falloff * height change per meter
// (density * (s1 - s0) when k is 0, which is plain exponential fog).
////////////////////////////////////////////////////////

uniform vec2 avFogExpParams;    //x = density at the camera height, y = height falloff (0 = exponential)
uniform vec3 avViewSpaceUp;     //World up in view space

//avViewPos: view space position of the point, afStart: distance where fog starts
float GetExpFogAmount(vec3 avViewPos, float afStart)
{
    float fDist = length(avViewPos);
    float fInvDist = 1.0 / max(fDist, 0.0001);

    float fS0 = min(afStart, fDist);
    float fS1 = fDist;

    //Height change per meter along the ray, times the falloff
    float fK = avFogExpParams.y * dot(avViewPos, avViewSpaceUp) * fInvDist;

    //Exponents limited so they stay valid floats (24 bit float cards too)
    float fKSafe = abs(fK) > 0.0001 ? fK : 0.0001;
    float fExpIntegral = (exp(clamp(-fKSafe * fS0, -40.0, 40.0)) - exp(clamp(-fKSafe * fS1, -40.0, 40.0))) / fKSafe;
    float fIntegral = abs(fK) > 0.0001 ? fExpIntegral : (fS1 - fS0);

    return 1.0 - exp(-max(fIntegral * avFogExpParams.x, 0.0));
}
