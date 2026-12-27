////////////////////////////////////////////////////////
// Object flash - Fragment Shader
//
// Makes a nice flash effect around objects.
////////////////////////////////////////////////////////

#version 120

varying vec3 gvNormal;

uniform sampler2D aDiffuse;
@define sampler_aDiffuse 0

// rgb = glow color of the object * strength, a = strength
uniform vec4 avColorMul;

void main()
{
    float fRimLight = dot(gvNormal, vec3(0.0, 0.0, -1.0));
    fRimLight = 1.0 - abs(fRimLight);

    fRimLight = min(pow(fRimLight, 0.5), 0.7);

    // The default glow color (0.5, 0.5, 1.0) becomes (0.175, 0.175, 0.5)
    gl_FragColor = texture2D(aDiffuse, gl_TexCoord[0].xy) * avColorMul * vec4(0.35, 0.35, 0.5, 1.0) * 0.7 * fRimLight;
}