////////////////////////////////////////////////////////
// A "lite" version of the light fragment shader for
// weaker video cards such as Ati 9550XL.
////////////////////////////////////////////////////////

#version 120
#extension GL_ARB_texture_rectangle : enable

@ifdef HardwareDepth
    @include helper_hardware_depth.glsl
@endif

@ifdef UseDither
    @include helper_dither.glsl
@endif

//--------------------------------------------------------------

varying vec3 gvFarPlanePos;

uniform vec3 avLightPos;
uniform float afInvLightRadius;
uniform vec4 avLightColor;

@ifdef DivideInFrag
    uniform float afNegFarPlane;
@endif

@ifdef UseSecondLight
    uniform vec3 avLightPos2;
    uniform float afInvLightRadius2;
    uniform vec4 avLightColor2;
@endif

@ifdef LightType_Spot
    @ifdef UseGobo
        uniform mat4 a_mtxSpotViewProj;
    @else
        uniform float afOneMinusCosHalfSpotFOV;
        uniform vec3 avLightForward;
    @endif
@endif

//--------------------------------------------------------------

uniform sampler2DRect aDiffuseMap;
@define sampler_aDiffuseMap 0

uniform sampler2DRect aDepthMap;
@define sampler_aDepthMap 2

uniform sampler1D aAttenuationMap;
@define sampler_aAttenuationMap 4

//The Radeon 9550 driver reads the color texture wrong in some two light shaders, so there are a few
//versions that read the textures in different ways. The light self-test picks one that works.
@ifdef UseSecondLight
    @ifdef SecondLightSharedFalloff
        //Both lights use aAttenuationMap
    @elseif SecondLightUnit5
        uniform sampler1D aAttenuationMap2;
        @define sampler_aAttenuationMap2 5
    @else
        uniform sampler1D aAttenuationMap2;
        @define sampler_aAttenuationMap2 6
    @endif
@endif

@ifdef LightType_Spot
    @ifdef UseGobo
        uniform sampler2D aGoboMap;
        @define sampler_aGoboMap 5
    @else
        uniform sampler1D aSpotFalloffMap;
        @define sampler_aSpotFalloffMap 5
    @endif
@endif

//--------------------------------------------------------------

@ifdef LiteNormals
//How much the surface faces the light, same curve as deferred_light_frag.glsl
float LightFacing(float afLDotN)
{
    @ifdef UseLightColorGrade
        return pow(max(afLDotN, 0.000001), 0.625);
    @else
        return clamp(afLDotN, 0.0, 1.0);
    @endif
}
@endif

void main()
{
    @ifdef SecondLightDepthFirst
        vec4 vDepthVal = texture2DRect(aDepthMap, gl_FragCoord.xy);
        vec4 vColorVal = texture2DRect(aDiffuseMap, gl_FragCoord.xy);
    @else
        vec4 vColorVal = texture2DRect(aDiffuseMap, gl_FragCoord.xy);
        vec4 vDepthVal = texture2DRect(aDepthMap, gl_FragCoord.xy);
    @endif

    @ifdef UseLightColorGrade
        vColorVal.xyz = mix(vColorVal.xyz, vColorVal.xyz * vColorVal.xyz, vec3(0.640, 0.764, 0.426));
    @endif

    @ifdef HardwareDepth
        //The depth map is the depth buffer (GBufferMode=2)
        float fDepth = HardwareDepthToLinear(vDepthVal.x);
    @elseif LiteNormals
        // All 24 bits: the light direction shows the 16 bit steps (6 mm) as bands near a light
        float fDepth = dot(vDepthVal.xyz, vec3(1.0, 1.0/255.0, 1.0/65025.0));
    @else
        // Manually unpack vDepthVal due to ati 9xxx 16bit mantissa
        float fDepth = dot(vDepthVal.xy, vec2(1.0, 1.0/255.0));
    @endif

    @ifdef DivideInFrag
        vec3 vPos;
        vPos.xy = (gvFarPlanePos.xy / gvFarPlanePos.z);
        vPos.z = afNegFarPlane;
        vPos.xyz *= fDepth;
    @else
        vec3 vPos = gvFarPlanePos * fDepth;
    @endif

    vec3 vLightDir = (avLightPos - vPos) * afInvLightRadius;
    @ifdef LiteNormals
        //Normal packed in the alpha of the depth and color targets (see
        //deferred_gbuffer_solid_frag.glsl), so it needs no extra texture lookup.
        //Unpacked it is vNormalEnc * fNormalMul - vec3(0, 0, 1).
        vec3 vNormalEnc = vec3(vec2(vDepthVal.w, vColorVal.w) * (2.0 * 1.7777) - 1.7777, 1.0);
        float fNormalMul = 2.0 / dot(vNormalEnc, vNormalEnc);

        float fLightDistSqr = dot(vLightDir, vLightDir);
        float fAttenuation = texture1D(aAttenuationMap, fLightDistSqr).x;
        vLightDir *= inversesqrt(fLightDistSqr);
        fAttenuation *= LightFacing(dot(vLightDir, vNormalEnc) * fNormalMul - vLightDir.z);
    @else
        float fAttenuation = texture1D(aAttenuationMap, dot(vLightDir, vLightDir)).x;
        vLightDir = normalize(vLightDir);
    @endif

    @ifdef LightType_Spot
        @ifdef UseGobo
            //The gobo is what fades the light out before the sides of its volume, a round cone gets cut off there
            vec4 vProjectedUv = a_mtxSpotViewProj * vec4(vPos, 1.0);
            vec3 vGoboVal = texture2DProj(aGoboMap, vProjectedUv).xyz;

            //No stencil buffer: nothing else limits the light to its frustum (also kills the back projection)
            @ifdef NoStencilLightClip
                vec2 vFrustumClip = step(abs(vProjectedUv.xy - vec2(0.5 * vProjectedUv.w)), vec2(0.5 * vProjectedUv.w));
                fAttenuation *= vFrustumClip.x * vFrustumClip.y;
            @endif
        @else
            float fOneMinusCos = 1.0 - dot(vLightDir, avLightForward);
            fAttenuation *= texture1D(aSpotFalloffMap, clamp(fOneMinusCos / afOneMinusCosHalfSpotFOV, 0.0, 1.0)).x;
        @endif
    @endif

    @ifdef UseSecondLight
        vec3 vLightDir2 = (avLightPos2 - vPos) * afInvLightRadius2;
        @ifdef LiteNormals
            float fLightDistSqr2 = dot(vLightDir2, vLightDir2);
            @ifdef SecondLightSharedFalloff
                float fAttenuation2 = texture1D(aAttenuationMap, fLightDistSqr2).x;
            @else
                float fAttenuation2 = texture1D(aAttenuationMap2, fLightDistSqr2).x;
            @endif
            fAttenuation2 *= LightFacing((dot(vLightDir2, vNormalEnc) * fNormalMul - vLightDir2.z) * inversesqrt(fLightDistSqr2));
        @else
            @ifdef SecondLightSharedFalloff
                float fAttenuation2 = texture1D(aAttenuationMap, dot(vLightDir2, vLightDir2)).x;
            @else
                float fAttenuation2 = texture1D(aAttenuationMap2, dot(vLightDir2, vLightDir2)).x;
            @endif
        @endif
        gl_FragColor.xyz = vColorVal.xyz * (avLightColor.xyz * fAttenuation + avLightColor2.xyz * fAttenuation2);
    @else
        gl_FragColor.xyz = vColorVal.xyz * avLightColor.xyz * fAttenuation;
        @ifdef LightType_Spot
            @ifdef UseGobo
                gl_FragColor.xyz *= vGoboVal;
            @endif
        @endif
    @endif

    @ifdef UseDither
        gl_FragColor.xyz = DitherColor(gl_FragColor.xyz, gl_FragCoord.xy);
    @endif
}

//--------------------------------------------------------------
