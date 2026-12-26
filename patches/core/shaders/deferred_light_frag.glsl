////////////////////////////////////////////////////////
// Deferred G-Buffer Light - Fragment Shader
//
// A shader applied to the accumlation buffer, using the
// G-buffer targets as input.
//
// Postion retrival from depth:
// The position gvFarPlanePos is at the far plane and the far x,y and z postions can be thought of as a "trinagle"
// The wanted position can also be thought of as a "triangle" with the same ratio as the far one. The ratio is expressed as
// the stored depth value since it is wanted_pos.z/farplane.
//
////////////////////////////////////////////////////////

#version 120

#extension GL_ARB_texture_rectangle : enable

@include helper_float_packing.glsl
@include helper_dither.glsl

//--------------------------------------------------------------


///////////////////////////////
// Shadow helper functions

float ShadowOffsetLookup(sampler2DShadow aShadowMap, vec4 avLocation, vec2 avOffset)
{
    return shadow2DProj(aShadowMap, vec4(avLocation.xy + (avOffset * avLocation.w), avLocation.z, avLocation.w) ).x;
}


//--------------------------------------------------------------



////////////////////
//Varying varaibles
varying vec3 gvFarPlanePos;    //The pixel postion projected to the far plane

@ifdef UseBatching
varying vec3 gvLightPosition;
varying vec4 gvLightColor;
varying float gfLightRadius;
@endif

////////////////////
//Uniform varaibles
@ifdef UseBatching
//Do nothing
@else
    uniform vec3 avLightPos;
uniform float afInvLightRadius;
uniform vec4 avLightColor;
uniform float afFalloff;
@endif

//Division is done with farplane
@ifdef DivideInFrag
uniform float afNegFarPlane;
@endif

uniform float afComplexity;

//Spotlight specfics
@ifdef LightType_Spot
    @ifdef UseGobo || UseShadowMap
        uniform mat4 a_mtxSpotViewProj;
    @endif

    @ifdef UseGobo
    @else
        uniform float afOneMinusCosHalfSpotFOV;
        uniform vec3 avLightForward;
    @endif

    @ifdef UseShadowMap
        @ifdef ShadowMapQuality_Low
        @elseif ShadowFilter_Grid
            uniform vec2 avShadowMapSize;    //In texels
        @else
            uniform vec2 avShadowMapOffsetMul;
        @endif
    @endif
//Point specfics
@else
    @ifdef UseGobo
        uniform mat4 a_mtxInvViewRotation;
    @endif
@endif

////////////////////
//Textures
uniform sampler2DRect  aDiffuseMap;
@define sampler_aDiffuseMap 0

uniform sampler2DRect  aNormalMap;
@define sampler_aNormalMap 1

uniform sampler2DRect  aDepthMap;
@define sampler_aDepthMap 2

@ifdef RenderTargets_4
    uniform sampler2DRect  aExtraMap;
    @define sampler_aExtraMap 3
@endif

uniform sampler1D  aAttenuationMap;
@define sampler_aAttenuationMap 4

@ifdef UseSSAO
    uniform sampler2DRect  aSSAOMap;
    @define sampler_aSSAOMap 5
@endif

////////////////////////////
//Additional textures

//Spot light
@ifdef LightType_Spot
    @ifdef UseGobo
        uniform sampler2D aGoboMap;
        @define sampler_aGoboMap 5
    @else
        uniform sampler1D aSpotFalloffMap;
        @define sampler_aSpotFalloffMap 5
    @endif
//Point light
@else
    uniform samplerCube aGoboMap;
    @define sampler_aGoboMap 5
@endif

//Shadow map
@ifdef UseShadowMap
    uniform sampler2DShadow aShadowMap;
    @define sampler_aShadowMap 6

    @ifdef ShadowMapQuality_Low
    @elseif ShadowFilter_Grid
    @else
        uniform sampler2D aShadowOffsetMap;
        @define sampler_aShadowOffsetMap 7
    @endif
@endif

//--------------------------------------------------------------

///////////////////////////////
// Main program
void main()
{
    /////////////////////////////////
    //Get values from samplers
    vec2 vMapCoords = gl_FragCoord.xy;
    vec4 vColorVal =  texture2DRect(aDiffuseMap, vMapCoords);
    vec4 vNormalVal = texture2DRect(aNormalMap, vMapCoords);
    vec4 vDepthVal =  texture2DRect(aDepthMap, vMapCoords);

    @ifdef UseLightColorGrade
        vColorVal.xyz = mix(vColorVal.xyz, vColorVal.xyz * vColorVal.xyz, vec3(0.468, 0.595, 0.252));
        @ifdef UseSSAO
            float fGradeSSAO = texture2DRect(aSSAOMap, vMapCoords * 0.5).x;
        @endif
    @else
    @ifdef UseSSAO
        vColorVal *= texture2DRect(aSSAOMap, vMapCoords * 0.5);    //SSAO should be half the size of the screen.
    @endif
    @endif

    @ifdef RenderTargets_4
        vec4 vExtraVal = texture2DRect(aExtraMap, vMapCoords);
    @endif

    /////////////////////////////////
    //When using batching, set up variables differently
    @ifdef UseBatching
        vec3 avLightPos = gvLightPosition;
        float afInvLightRadius = gfLightRadius;
        vec4 avLightColor = gvLightColor;
        float afFalloff = 1.0;
    @endif

    /////////////////////////////////
    // Get postion

    //32 bit has packed depth
    @ifdef Deferred_32bit
        float fDepth = UnpackVec3ToFloat(vDepthVal.xyz);

        @ifdef DivideInFrag
            vec3 vPos;
            vPos.xy = (gvFarPlanePos.xy / gvFarPlanePos.z);
            vPos.z =  afNegFarPlane;
            vPos.xyz *= fDepth;
        @else
            vec3 vPos = gvFarPlanePos * fDepth;
        @endif
    //64 bit stores postion directly
    @elseif Deferred_64bit
        vec3 vPos = vDepthVal.xyz;
    @endif


    /////////////////////////////////
    // Light direction and attenuation
    vec3 vLightDir = (avLightPos - vPos)*afInvLightRadius;
    float fAttenuatuion =  texture1D(aAttenuationMap,dot(vLightDir,vLightDir)).x;
    vLightDir = normalize( vLightDir );

    //////////////////////////////
    //Spot attentuation / gobo
    @ifdef LightType_Spot
        @ifdef UseGobo
            vec4 vProjectedUv = a_mtxSpotViewProj * vec4(vPos,1.0);
            vec3 vGoboVal = texture2DProj(aGoboMap, vProjectedUv).xyz;

            //No stencil buffer: nothing else limits the light to its frustum (also kills the back projection)
            @ifdef NoStencilLightClip
                vec2 vFrustumClip = step(abs(vProjectedUv.xy - vec2(0.5 * vProjectedUv.w)), vec2(0.5 * vProjectedUv.w));
                fAttenuatuion *= vFrustumClip.x * vFrustumClip.y;
            @endif
        @else
            float fOneMinusCos = 1.0 - dot( vLightDir,  avLightForward);
            fAttenuatuion *= texture1D(aSpotFalloffMap, fOneMinusCos / afOneMinusCosHalfSpotFOV).x;
        @endif
    //////////////////////////////
    //Point gobo
    @else
        @ifdef UseGobo
            vec4 vWorldLightDir = a_mtxInvViewRotation * vec4(vLightDir,1.0);
            vec3 vGoboVal = textureCube(aGoboMap, vWorldLightDir.xyz).xyz;
        @endif
    @endif

    /////////////////////////////////
    //Unpack normal and normalize (if needed)
    @ifdef Deferred_32bit
        vec3 vNormal = vNormalVal.xyz*2.0 - 1.0;
    @elseif Deferred_64bit
        vec3 vNormal = vNormalVal.xyz;
    @endif

    @ifdef UseSpecular
    vNormal = normalize(vNormal);
    @endif

    /////////////////////////////////
    //Calculate diffuse color
    float fLDotN = max( dot( vLightDir, vNormal.xyz), 0.0);
    @ifdef UseLightColorGrade
        @ifdef UseSSAO
            fLDotN *= fGradeSSAO;
        @endif
        fLDotN = pow(max(fLDotN, 0.000001), 0.625);
    @endif
    vec3 vDiffuse = vColorVal.xyz * avLightColor.xyz * fLDotN;

    /////////////////////////////////
    //Calculate specular color
    @ifdef UseSpecular
        @ifdef RenderTargets_4
            float fSpecIntensity = vExtraVal.x;
            float fSpecPower = vExtraVal.y;
        @else
            float fSpecIntensity = vNormalVal.w;
            float fSpecPower = vDepthVal.w;
        @endif

        vec3 vEyeDir = normalize(-vPos);
        vec3 vHalfVec = normalize(vLightDir + vEyeDir);
        fSpecPower = exp2(fSpecPower * 10.0) + 1.0;//Range 0 - 1024
        @ifdef SpecularModel_Improved
            ////////////////
            // Energy conserving Blinn-Phong with Schlick's Fresnel.
            // Normalized: (n + 8) / 8pi keeps the energy of the highlight the same at any gloss,
            // so sharp highlights get brighter and broad ones dimmer. Divided by its value at
            // power 32, so mid gloss materials keep about their vanilla brightness.
            const float kfReferencePower = 32.0;
            float fNormalization = (fSpecPower + 8.0) / (kfReferencePower + 8.0);

            // Fresnel: reflection rises towards 1 at grazing angles. Materials with (almost) no
            // specular stay without, the rise is scaled down below an intensity of 0.02.
            float fEyeDotHalf = clamp(dot(vEyeDir, vHalfVec), 0.0, 1.0);
            float fFresnelEdge = pow(1.0 - fEyeDotHalf, 5.0);
            float fSpecReflect = fSpecIntensity + (min(fSpecIntensity * 50.0, 1.0) - fSpecIntensity) * fFresnelEdge;

            // Fade out where the surface turns away from the light, so no highlight shows on
            // the dark side
            float fFacingFade = clamp(dot(vLightDir, vNormal.xyz) * 32.0, 0.0, 1.0);

            float fSpec = pow(clamp(dot(vHalfVec, vNormal.xyz), 0.0, 1.0), fSpecPower) * fNormalization;
            vec3 vSpecular = vec3(avLightColor.w * min(fSpecReflect * fSpec, 1.0) * fFacingFade);
        @else
            vec3 vSpecular = vec3(avLightColor.w * fSpecIntensity *  pow( clamp( dot( vHalfVec, vNormal.xyz), 0.0, 1.0),fSpecPower ) );
        @endif
        vSpecular *= avLightColor.xyz;
    @endif

    /////////////////////////////////
    // Caclulate shadow (if any)

    @ifdef UseShadowMap && LightType_Spot
        @ifdef UseGobo
        @else
            vPos += vNormal * (1.0 - dot(vNormal, vLightDir)) * 0.03;
            vec4 vProjectedUv = a_mtxSpotViewProj * vec4(vPos,1.0);
        @endif

        float fShadowSum = 1.0;

        ////////////////
        // With dynamic branching, pixels facing away from the light get no light from it
        // anyway, so they skip the shadow map lookups (and are fully shadowed).
        @ifdef ShaderModel_4
        if(dot(vNormal.xyz, vLightDir) <= 0.0)
        {
            fShadowSum = 0.0;
        }
        else
        {
        @endif

        ////////////////////////
        // No Smoothing
        @ifdef ShadowMapQuality_Low
    
        fShadowSum = shadow2DProj(aShadowMap, vProjectedUv).x;

        ///////////////////////
        // Grid filter: a box of $ShadowGridSize x $ShadowGridSize shadow map texels around the
        // pixel. Each texel is compared once and weighted by how much of it the box covers,
        // so the result is smooth below a texel and has no noise. No branching needed.
        @elseif ShadowFilter_Grid
            vec3 vShadowUv = vProjectedUv.xyz / vProjectedUv.w;

            //Start of the box in texels, its whole part and fraction
            vec2 vBoxStart = vShadowUv.xy * avShadowMapSize - vec2(float($ShadowGridSize) * 0.5);
            vec2 vFirstTexel = floor(vBoxStart);
            vec2 vFrac = vBoxStart - vFirstTexel;
            vec2 vInvShadowMapSize = vec2(1.0) / avShadowMapSize;

            fShadowSum = 0.0;
            for(int y=0; y<=$ShadowGridSize; y++)
            {
                //Overlap of texel row y ([y, y+1]) with the box ([frac, frac+size])
                float fWeightY = min(float(y) + 1.0, vFrac.y + float($ShadowGridSize)) - max(float(y), vFrac.y);

                for(int x=0; x<=$ShadowGridSize; x++)
                {
                    float fWeightX = min(float(x) + 1.0, vFrac.x + float($ShadowGridSize)) - max(float(x), vFrac.x);

                    vec2 vTexelUv = (vFirstTexel + vec2(float(x), float(y)) + 0.5) * vInvShadowMapSize;
                    fShadowSum += shadow2D(aShadowMap, vec3(vTexelUv, vShadowUv.z)).x * fWeightX * fWeightY;
                }
            }
            fShadowSum *= 1.0 / float($ShadowGridSize * $ShadowGridSize);

        ///////////////////////
        // Jittered filter (vanilla): random offsets in a disk the size of the light's blur amount
        @else
                //Set up variables
                fShadowSum = 0.0;
                float fJitterZ =0.0;
                vec2 vScreenJitterCoord = gl_FragCoord.xy * $ShadowJitterLookupMul;

                vScreenJitterCoord.y = fract(vScreenJitterCoord.y);     //Make sure the coord is in 0 - 1 range
                vScreenJitterCoord.y *= 1.0 / float($ShadowJitterSamplesDiv2);     //Access only first texture piece

                ////////////////
                // Shader Model 3, Dynamic Branching available
                @ifdef ShaderModel_4
                ////////////////
                // Cheap pre-test
                //  Note1: division must occur when getting samples else gfx card gets angry.)
                //  Note2: It _must_ be division! doing sample * 1/8 will fail!!
                for(int i=0; i<2; i++)
                {
                    vec2 vJitterLookupCoord = vec2(vScreenJitterCoord.x, vScreenJitterCoord.y + fJitterZ);

                    vec4 vOffset = texture2D(aShadowOffsetMap, vJitterLookupCoord) *2.0-1.0;

                    fShadowSum += ShadowOffsetLookup(aShadowMap, vProjectedUv, vec2(vOffset.xy) * avShadowMapOffsetMul ) / 4.0;
                    fShadowSum += ShadowOffsetLookup(aShadowMap, vProjectedUv, vec2(vOffset.zw) * avShadowMapOffsetMul ) / 4.0;

                    fJitterZ += 1.0 / float($ShadowJitterSamplesDiv2);
                }

                ////////////////
                // Check if in penumbra
                if(fShadowSum > 0.0 && fShadowSum < 1.0)
                {
                    //Multiply, so the X presamples only affect their part (X/all_samples) of samples taken.
                    fShadowSum *= 4.0 / float($ShadowJitterSamples);

                    ////////////////
                    // Fullscale filtering
                    for(int i=0; i<$ShadowJitterSamplesDiv2-2; i++)
                    {
                        vec2 vJitterLookupCoord = vec2(vScreenJitterCoord.x, vScreenJitterCoord.y + fJitterZ); //Not that coords are 0-1!

                        vec4 vOffset = texture2D(aShadowOffsetMap, vJitterLookupCoord) *2.0 - 1.0;

                        fShadowSum += ShadowOffsetLookup(aShadowMap, vProjectedUv, vec2(vOffset.xy) * avShadowMapOffsetMul ) / float($ShadowJitterSamples);
                        fShadowSum += ShadowOffsetLookup(aShadowMap, vProjectedUv, vec2(vOffset.zw) * avShadowMapOffsetMul ) / float($ShadowJitterSamples);

                        fJitterZ += 1.0 / float($ShadowJitterSamplesDiv2);
                    }

                    //vDiffuse.xyz = vec3(0,0,1);
                }
                /////////////////////
                // No Dynamic Branching
                @else
                    for(int i=0; i<$ShadowJitterSamplesDiv2; i++)
                    {
                        vec2 vJitterLookupCoord = vec2(vScreenJitterCoord.x, vScreenJitterCoord.y + fJitterZ);

                        vec4 vOffset = texture2D(aShadowOffsetMap, vJitterLookupCoord) *2.0 - 1.0;

                        fShadowSum += ShadowOffsetLookup(aShadowMap, vProjectedUv, vec2(vOffset.xy) * avShadowMapOffsetMul );
                        fShadowSum += ShadowOffsetLookup(aShadowMap, vProjectedUv, vec2(vOffset.zw) * avShadowMapOffsetMul );

                        fJitterZ += 1.0 / float($ShadowJitterSamplesDiv2);
                    }

                    fShadowSum /= float($ShadowJitterSamples);
                @endif

        @endif

        @ifdef ShaderModel_4
        }
        @endif

        /////////////////////
        // Add shadow sum to attenuation
        fAttenuatuion *= fShadowSum;
    @endif
        
    /////////////////////////////////
    //Final color
    @ifdef UseSpecular
        @ifdef UseGobo
            gl_FragColor.xyz = (vSpecular + vDiffuse) * vGoboVal * fAttenuatuion;
        @else
            gl_FragColor.xyz = (vSpecular + vDiffuse) * fAttenuatuion;
        @endif
    @else
        @ifdef UseGobo
            gl_FragColor.xyz = vDiffuse * vGoboVal * fAttenuatuion;
        @else
            gl_FragColor.xyz = vDiffuse * fAttenuatuion;
        @endif
    @endif

    @ifdef UseDither
        gl_FragColor.xyz = DitherColor(gl_FragColor.xyz, gl_FragCoord.xy);
    @endif

    @ifdef DebugComplexity
        gl_FragColor.xyz = vec3(afComplexity);
    @endif
}

