////////////////////////////////////////////////////////
// Deferred SSAO Apply - Fragment Shader
//
// Multiplies the SSAO (rendered at a lower resolution) onto the G-buffer color.
// Plain bilinear filtering blends the occlusion of a background pixel into the
// edge of an object in front of it (and the other way around), which shows as a
// dark halo around objects. The four nearest SSAO texels are weighted by how
// close their depth is to the depth of the full size pixel instead.
////////////////////////////////////////////////////////
#version 120
#extension GL_ARB_texture_rectangle : enable

@include helper_float_packing.glsl

uniform sampler2DRect ssaoMap;
@define sampler_ssaoMap 0

uniform sampler2DRect ssaoDepthMap;
@define sampler_ssaoDepthMap 1

uniform sampler2DRect depthMap;
@define sampler_depthMap 2

//Full size pixels per SSAO texel
uniform float afSizeDiv;

@ifdef Deferred_64bit
	uniform float afNegInvFarPlane;
@endif

//Relative depth difference where a texel stops counting (0.05 = 5% of the distance)
const float kfDepthTolerance = 0.05;

void main()
{
	///////////////
	// Depth of this pixel, same units as the SSAO depth (0-1 of the far plane)
	vec4 vDepthVal = texture2DRect(depthMap, gl_FragCoord.xy);
	@ifdef Deferred_32bit
		float fCoreDepth = UnpackVec3ToFloat(vDepthVal.xyz);
	@else
		float fCoreDepth = vDepthVal.z * afNegInvFarPlane;
	@endif

	///////////////
	// The 4 nearest SSAO texels and their bilinear weights
	vec2 vCoord = gl_FragCoord.xy / afSizeDiv - 0.5;
	vec2 vBase = floor(vCoord) + 0.5;
	vec2 vFrac = vCoord - floor(vCoord);

	vec2 vCoord00 = vBase;
	vec2 vCoord10 = vBase + vec2(1.0, 0.0);
	vec2 vCoord01 = vBase + vec2(0.0, 1.0);
	vec2 vCoord11 = vBase + vec2(1.0, 1.0);

	vec4 vBilinear = vec4(	(1.0 - vFrac.x) * (1.0 - vFrac.y),
							vFrac.x * (1.0 - vFrac.y),
							(1.0 - vFrac.x) * vFrac.y,
							vFrac.x * vFrac.y);

	vec4 vDepth = vec4(	texture2DRect(ssaoDepthMap, vCoord00).x,
						texture2DRect(ssaoDepthMap, vCoord10).x,
						texture2DRect(ssaoDepthMap, vCoord01).x,
						texture2DRect(ssaoDepthMap, vCoord11).x);

	vec3 vOcc00 = texture2DRect(ssaoMap, vCoord00).xyz;
	vec3 vOcc10 = texture2DRect(ssaoMap, vCoord10).xyz;
	vec3 vOcc01 = texture2DRect(ssaoMap, vCoord01).xyz;
	vec3 vOcc11 = texture2DRect(ssaoMap, vCoord11).xyz;

	///////////////
	// Depth weights. A small part of the bilinear weight is always kept, so a pixel where
	// no texel matches (thin objects) still gets a smooth result.
	float fInvTolerance = 1.0 / max(fCoreDepth * kfDepthTolerance, 0.00001);
	vec4 vDepthWeight = clamp(vec4(1.0) - abs(vDepth - vec4(fCoreDepth)) * fInvTolerance, 0.0, 1.0);
	vec4 vWeight = vBilinear * (vDepthWeight + vec4(0.001));

	vec3 vOcc = (vOcc00 * vWeight.x + vOcc10 * vWeight.y + vOcc01 * vWeight.z + vOcc11 * vWeight.w) /
				dot(vWeight, vec4(1.0));

	gl_FragColor = vec4(vOcc, 1.0);
}
