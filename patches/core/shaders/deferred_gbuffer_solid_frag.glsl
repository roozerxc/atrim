////////////////////////////////////////////////////////
// Deferred G-Buffer Solid - Fragment Shader
//
//
////////////////////////////////////////////////////////

#version 120
#extension GL_ARB_texture_rectangle : enable
@ifdef UseParallax && Feature_TextureLod
#extension GL_ARB_shader_texture_lod : enable
@endif

@include helper_float_packing.glsl
@include helper_reflection.glsl
@ifdef GBufferLiteNormals
    @include helper_dither.glsl
@endif

////////////////////
//Normal interpolated values
varying vec3 gvNormal;

@ifdef UseNormalMapping
    varying vec3 gvTangent;
    varying vec3 gvBinormal;
@endif

/////////////////////
//Extra interpolated values

//32 bit G-Buffer
@ifdef Deferred_32bit
    varying float gfLinearDepth;
@endif

//64 bit G-Buffer
@ifdef Deferred_64bit || UseEnvMap
    varying vec3 gvVertexPos;
@endif

////////////////////
//Textures
uniform sampler2D aDiffuseMap;
@define sampler_aDiffuseMap 0

@ifdef UseNormalMapping
    uniform sampler2D aNormalMap;
    @define sampler_aNormalMap 1
@endif

@ifdef UseSpecular
    uniform sampler2D aSpecularMap;
    @define sampler_aSpecularMap 2
@endif

@ifdef UseParallax
    uniform sampler2D aHeightMap;
    @define sampler_aHeightMap 3

    uniform vec2 avHeightMapScaleAndBias;
    uniform float afHeightMapMaxDepth;   //Deepest value in the height map (0-1), relief only

    varying vec3 gvTangentEyePos;

    @ifdef Feature_TextureLod
        varying vec3 gvParallaxViewPos;  //View space position, for the per pixel tangent frame
    @endif
@endif

@ifdef UseEnvMap
    uniform samplerCube aEnvMap;
    @define sampler_aEnvMap 4

    uniform vec2 avFresnelBiasPow;
    uniform mat4 a_mtxInvViewRotation;
@endif

@ifdef UseCubeMapAlpha
    uniform sampler2D aEnvMapAlphaMap;
    @define sampler_aEnvMapAlphaMap 5
@endif

//--------------------------------------------------

///////////////////////////////
// Texture sampling with parallax
//
// Parallax moves the texture coordinates per pixel, and at the edges of relief steps
// neighbouring pixels can be far apart in the texture. Mip-mapping then sees a huge
// texture coordinate change and picks a tiny mip level, which gives blocky 2x2 pixel
// edges. With GL_ARB_shader_texture_lod the textures are sampled with the derivatives
// of the unmodified coordinates instead, so the mip level is the same as without parallax.
// Without it, this is plain texture2D() (same as before).

@ifdef UseParallax && Feature_TextureLod
    vec2 mvUvDx;
    vec2 mvUvDy;
@endif

vec4 SampleUv(sampler2D aMap, vec2 avUv)
{
    @ifdef UseParallax && Feature_TextureLod
        return texture2DGradARB(aMap, avUv, mvUvDx, mvUvDy);
    @else
        return texture2D(aMap, avUv);
    @endif
}

//--------------------------------------------------

///////////////////////////////
// Parallax eye vector
//
// The eye vector in tangent space decides which way parallax moves the texture. The vertex
// version (gvTangentEyePos) uses the mesh's tangents, and on many shipped meshes those don't
// match the UV layout: dungeonbase atlas pieces (stairs, pillar/bridge*) share vertices
// between faces whose texture islands are rotated or mirrored, so a quarter to a third of
// their surface has tangents more than 45 degrees off. Parallax then moves the texture the
// wrong way and swirls around the point you look at.
// With derivatives (shader model 3 cards, see Feature_TextureLod) the frame is built per
// pixel from the screen space change of position and UV instead, so it always follows the
// texture. Directions are the UV gradients (normalized), which is what a parallax offset in
// UV space needs, also where UVs are skewed. Normal mapping still uses the vertex tangents.

//afMetersPerUv: world size of one UV unit at this pixel (larger of u and v), 0 if unknown.
vec3 GetParallaxEyeVec(out float afMetersPerUv)
{
    afMetersPerUv = 0.0;

    @ifdef UseParallax && Feature_TextureLod
        vec3 vDp1 = dFdx(gvParallaxViewPos);
        vec3 vDp2 = dFdy(gvParallaxViewPos);

        //Normal of the actual surface, not the vertex normal: blocky meshes such as the
        //dungeonbase stairs and pillars smooth their normals across hard 90 degree edges (on
        //nearly all of their surface the vertex normal is >20 degrees off, mostly >40), so the
        //frame leaned toward the edges and parallax warped across each step. Lighting keeps
        //the smooth normals.
        vec3 vFaceCross = cross(vDp1, vDp2);
        float fFaceLen = dot(vFaceCross, vFaceCross);
        if(fFaceLen < 1e-30)
        {
            return normalize(gvTangentEyePos);
        }
        vec3 vN = vFaceCross * inversesqrt(fFaceLen);
        if(dot(vN, gvNormal) < 0.0) vN = -vN;

        vec3 vDp2Perp = cross(vDp2, vN);
        vec3 vDp1Perp = cross(vN, vDp1);
        vec3 vU = vDp2Perp * mvUvDx.x + vDp1Perp * mvUvDy.x;
        vec3 vV = vDp2Perp * mvUvDx.y + vDp1Perp * mvUvDy.y;

        //Both come out multiplied by this; only its sign matters once normalized.
        float fDet = dot(cross(vDp1, vDp2), vN);
        float fULen = dot(vU, vU);
        float fVLen = dot(vV, vV);

        //Degenerate UVs (or no UV change across the pixel): fall back to the vertex tangents
        if(fULen < 1e-30 || fVLen < 1e-30 || abs(fDet) < 1e-30)
        {
            return normalize(gvTangentEyePos);
        }

        //|vU| = |fDet| * |grad u|, and 1 / |grad u| is the world length of one u unit
        afMetersPerUv = abs(fDet) * inversesqrt(min(fULen, fVLen));

        float fSign = fDet < 0.0 ? -1.0 : 1.0;
        vU *= fSign * inversesqrt(fULen);
        vV *= fSign * inversesqrt(fVLen);

        vec3 vPos = gvParallaxViewPos;
        return normalize(vec3(dot(vPos, vU), dot(vPos, vV), dot(-vPos, vN)));
    @elseif UseParallax
        return normalize(gvTangentEyePos);
    @else
        return vec3(0.0, 0.0, 1.0);
    @endif
}

//--------------------------------------------------

///////////////////////////////
// Relief mapping helpers

@ifdef UseParallax && Feature_TextureLod
    //Relaxed search along the ray (t = 0 at the top, 1 at the deepest point), then a
    //secant refinement. Each step is the average of a fixed step and the distance down
    //to the surface below, so the ray moves quickly through empty space and slows down
    //near the surface. It stops at the first point under the surface, so most pixels
    //take far fewer samples than a plain linear search, and 3 secant steps between the
    //last two points pinpoint the hit as well as 6 binary steps did.
    //The number of fixed steps follows the view angle and is not rounded, so the step
    //size changes smoothly as the view turns (whole steps appearing shimmered when moving).
    //(Dynamic loops: fine here, since the gradients are given explicitly.)
    vec3 RayRelaxedIntersection(sampler2D aHeightMap, float afViewZ, vec3 avStart, vec3 avEyeVec)
    {
        const int lMaxSearchSteps = 24;
        float fStepSize = 1.0 / mix(float(lMaxSearchSteps), 6.0, afViewZ);

        //Depth change per t, to turn a depth distance into a ray distance
        float fInvEyeZ = 1.0 / max(avEyeVec.z, 0.0001);

        float fT = 0.0;
        float fDist = SampleUv(aHeightMap, avStart.xy).w - avStart.z;   //> 0 above the surface
        float fPrevT = 0.0;
        float fPrevDist = fDist;

        for(int i=0; i<lMaxSearchSteps; i++)
        {
            if(fDist <= 0.0 || fT >= 1.0) break;

            fPrevT = fT;
            fPrevDist = fDist;

            fT = min(fT + (fStepSize + fDist * fInvEyeZ) * 0.5, 1.0);
            vec3 vPos = avStart + avEyeVec * fT;
            fDist = SampleUv(aHeightMap, vPos.xy).w - vPos.z;
        }

        //Never got under the surface (or started under it): nothing to refine
        if(fDist > 0.0 || fT <= 0.0) return avStart + avEyeVec * fT;

        //Secant steps between the last point above (fPrevT) and the first under (fT)
        float fAboveT = fPrevT;
        float fAboveDist = fPrevDist;
        float fUnderT = fT;
        float fUnderDist = fDist;
        for(int i=0; i<3; i++)
        {
            float fNewT = fAboveT + (fUnderT - fAboveT) * fAboveDist / max(fAboveDist - fUnderDist, 0.00001);
            vec3 vPos = avStart + avEyeVec * fNewT;
            float fNewDist = SampleUv(aHeightMap, vPos.xy).w - vPos.z;

            if(fNewDist > 0.0)
            {
                fAboveT = fNewT;
                fAboveDist = fNewDist;
            }
            else
            {
                fUnderT = fNewT;
                fUnderDist = fNewDist;
            }
        }

        return avStart + avEyeVec * (fAboveT + (fUnderT - fAboveT) * fAboveDist / max(fAboveDist - fUnderDist, 0.00001));
    }
@else
    //Fixed number of steps (unrolled), for cards without explicit gradients.
    void RayLinearIntersection(sampler2D aHeightMap, float afViewZ, inout vec3 avPosition, inout vec3 avEyeVec)
    {
        const int lSearchSteps = 16;

        avEyeVec /= float(lSearchSteps);     //Split up the eye vector into the number of steps

        for(int i=0; i<lSearchSteps-1; i++)
        {
            float fDepth = SampleUv(aHeightMap, avPosition.xy).w;
            if(avPosition.z < fDepth) avPosition += avEyeVec;
        }
    }
@endif

void RayBinaryIntersection(sampler2D aHeightMap, inout vec3 avPosition, inout vec3 avEyeVec)
{
    const int lSearchSteps = 6;
    for(int i=0; i<lSearchSteps; i++)
    {
        float fDepth = SampleUv(aHeightMap, avPosition.xy).w;
        if(avPosition.z < fDepth)
            avPosition += avEyeVec;

        avEyeVec *= 0.5;
        avPosition -= avEyeVec;
    }
}

//--------------------------------------------------

///////////////////////////////
// Main program
void main()
{
    @ifdef UseParallax && Feature_TextureLod
        mvUvDx = dFdx(gl_TexCoord[0].xy);
        mvUvDy = dFdy(gl_TexCoord[0].xy);
    @endif

    //////////////////////////////////
    //Diffuse
    @ifdef UseParallax
        //SIMPLE PARALLAX, FORCED BY THE MATERIAL:
        //(height map scale outside the range relief works with, see MaterialType_BasicSolid.cpp)
        @ifdef UseSimpleParallax
            float fMetersPerUv;
            vec3 vEyeVec = GetParallaxEyeVec(fMetersPerUv);
            float fHeight = texture2D(aHeightMap, gl_TexCoord[0].xy).w;

            float fDisplacement = fHeight * avHeightMapScaleAndBias.x;

            vec2 vTexCoord = (vEyeVec * fDisplacement + gl_TexCoord[0].xyz).xy;

        //RELIEF PARALLAX:
        @elseif ParallaxMethod_Relief
            float fMetersPerUv;
            vec3 vEyeVec = GetParallaxEyeVec(fMetersPerUv);

            float fViewZ = abs(vEyeVec.z);

            //roozy: Fix hardware freeze from dividing by zero in the eye vector Z
            //(sign() is 0 for 0, which still divided by zero, so pick the sign by hand.)
            //The limit also caps how far the ray goes at grazing angles (at most ~6.7x the
            //height map scale, was 20x), which is where relief steps and swimming were worst.
            float fEyeVectorZ = (vEyeVec.z < 0.0 ? -1.0 : 1.0) * max(fViewZ, 0.15);

            //Get give eyevec the length so it reaches bottom.
            vEyeVec *= 1.0 / fEyeVectorZ;
            
            //Apply scale and bias
            //Relief follows the ray all the way down, so the material's depth shows in full and
            //grows at grazing angles. Content was tuned for simple parallax (vanilla never used
            //relief), and many materials ask for far more depth than they look like they have:
            //dungeonbase (scale 0.1, deepest 0.13, ~9-13 m per UV) is 12-16 cm deep. Cap the
            //deepest point of the height map at kfReliefMaxDepth metres (8 cm).
            const float kfReliefMaxDepth = 0.08;
            float fHeightScale = avHeightMapScaleAndBias.x;
            if(fMetersPerUv > 0.0)
            {
                fHeightScale = min(fHeightScale, kfReliefMaxDepth / (fMetersPerUv * afHeightMapMaxDepth));
            }
            vEyeVec.xy *= fHeightScale;

            //End the ray at the deepest point of the height map instead of at depth 1, so
            //all search steps fall where the surface can actually be.
            vEyeVec *= afHeightMapMaxDepth;
            //vec2 vBiasPosOffset = vEyeVec.xy * avHeightMapScaleAndBias.y; <- not working! because the ray casting buggers out when u are really close!
            
            //Get the postion to start the search from. 0 since we start at the top.
            vec3 vHeightMapPos = vec3(gl_TexCoord[0].xy, 0.0); 
            
            
            @ifdef Feature_TextureLod
                vHeightMapPos = RayRelaxedIntersection(aHeightMap, fViewZ, vHeightMapPos, vEyeVec);
            @else
                //Do a linear search to find the first intersection.
                RayLinearIntersection(aHeightMap, fViewZ, vHeightMapPos, vEyeVec);

                //Do a binary search between start and first intersection to pinpoint the postion.
                RayBinaryIntersection(aHeightMap,vHeightMapPos,  vEyeVec);
            @endif
            
            vec2 vTexCoord = vHeightMapPos.xy;
        @else    
            float fMetersPerUv;
            vec3 vEyeVec = GetParallaxEyeVec(fMetersPerUv);
            float fHeight = texture2D(aHeightMap, gl_TexCoord[0].xy).w;

            float fDisplacement = fHeight * avHeightMapScaleAndBias.x;

            vec2 vTexCoord = (vEyeVec * fDisplacement + gl_TexCoord[0].xyz).xy;
        @endif

        vec4 vDiffuseColor = SampleUv(aDiffuseMap, vTexCoord);

    @else
        vec2 vTexCoord = gl_TexCoord[0].xy;
        vec4 vDiffuseColor = texture2D(aDiffuseMap, vTexCoord);
    @endif


    //////////////////////////////////
    //Set Diffuse color if no environemnt mapping is used.
    @ifdef UseEnvMap || GBufferLiteNormals
    @else
        gl_FragData[0] = vDiffuseColor;
    @endif

    //////////////////////////////////
    //Normal
    //Lite: always the vertex normal. Materials with parallax have UseNormalMapping set for its
    //tangents, and they would be the only ones lit with their normal map.
    @ifdef GBufferLiteNormals
        vec3 vScreenNormal = normalize(gvNormal);
    @elseif UseNormalMapping
        vec3 vNormal = SampleUv(aNormalMap, vTexCoord).xyz - 0.5; //No need for full unpack x*2-1, becuase normal is normalized. (but now we do not normalize...)
        vec3 vScreenNormal = normalize(vNormal.x * gvTangent + vNormal.y * gvBinormal + vNormal.z * gvNormal);
    @else
        vec3 vScreenNormal = normalize(gvNormal);
    @endif

    //Lite G-buffer: no normal target, so the normal goes in the two spare channels (depth and
    //color alpha), as a stereographic projection. The scale covers normals up to 121 degrees
    //away from the view axis, visible surfaces do not get further than that.
    @ifdef GBufferLiteNormals
        vec2 vPackedNormal = vScreenNormal.xy * (0.5 / 1.7777) / max(vScreenNormal.z + 1.0, 0.05) + 0.5;
        //8 bits per axis: a whole flat floor rounds the same way, so its brightness would jump in
        //steps when the camera turns (and curved surfaces get bands). Noise hides the steps.
        vPackedNormal += DitherNoise(gl_FragCoord.xy) * (1.0 / 255.0);
        @ifdef UseEnvMap
        @else
            gl_FragData[0] = vec4(vDiffuseColor.xyz, vPackedNormal.y);
        @endif
    @endif

    //If 32 bit we need to pack, else no packing is needed.
    @ifdef GBufferLite || GBufferAlbedoOnly
    @elseif Deferred_32bit
        gl_FragData[1].xyz = vScreenNormal*0.5 + 0.5;
    @elseif Deferred_64bit
        gl_FragData[1].xyz = vScreenNormal;
    @endif

    //////////////////////////////////
    //Environment Map
    @ifdef UseEnvMap
        vec3 vCameraSpaceEyeVec = normalize(gvVertexPos);

        vec3 vEnvUv = reflect(vCameraSpaceEyeVec, vScreenNormal);
        vEnvUv = (a_mtxInvViewRotation * vec4(vEnvUv,1)).xyz;

        vec4 vReflectionColor = textureCube(aEnvMap, vEnvUv);

        float afEDotN = max(dot(-vCameraSpaceEyeVec, vScreenNormal),0.0);
        float fFresnel = Fresnel(afEDotN, avFresnelBiasPow.x, avFresnelBiasPow.y);

        @ifdef UseCubeMapAlpha
            float fEnvMapAlpha = SampleUv(aEnvMapAlphaMap, vTexCoord).w;
            vReflectionColor *= fEnvMapAlpha;
        @endif

        @ifdef GBufferLiteNormals
            gl_FragData[0] = vec4(vDiffuseColor.xyz + vReflectionColor.xyz * fFresnel, vPackedNormal.y);
        @else
            gl_FragData[0] = vDiffuseColor + vReflectionColor * fFresnel;
        @endif
    @endif

    //////////////////////////////////
    //Depth
    @ifdef GBufferAlbedoOnly
    @elseif GBufferLiteSparse
        @ifdef GBufferLiteNormals
            gl_FragData[2] = vec4(PackFloatInVec3(gfLinearDepth), vPackedNormal.x);
        @else
            gl_FragData[2] = vec4(PackFloatInVec3(gfLinearDepth), 0.0);
        @endif
    @elseif GBufferLite
        @ifdef GBufferLiteNormals
            gl_FragData[1] = vec4(PackFloatInVec3(gfLinearDepth), vPackedNormal.x);
        @else
            gl_FragData[1] = vec4(PackFloatInVec3(gfLinearDepth), 0.0);
        @endif
    @elseif Deferred_32bit
        gl_FragData[2].xyz = PackFloatInVec3(gfLinearDepth);
    @elseif Deferred_64bit
        gl_FragData[2].xyz = gvVertexPos;
    @endif

    //////////////////////////////////
    //Specular
    @ifdef GBufferLite || GBufferAlbedoOnly
    @elseif RenderTargets_4
        @ifdef UseSpecular
            gl_FragData[3].xy = SampleUv(aSpecularMap, vTexCoord).xy;
        @else
            gl_FragData[3].xy = vec2(0.0);
        @endif
    @else
        @ifdef UseSpecular
            vec2 vSpecVals = SampleUv(aSpecularMap, vTexCoord).xy;
            gl_FragData[1].w = vSpecVals.x;
            gl_FragData[2].w = vSpecVals.y;
        @else
            gl_FragData[1].w = 0.0;
            gl_FragData[2].w = 0.0;
        @endif
    @endif
}