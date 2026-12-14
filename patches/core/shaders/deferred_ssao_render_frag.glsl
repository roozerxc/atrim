#version 120

#extension GL_ARB_texture_rectangle : enable

uniform float afFarPlane;

uniform float afScatterLengthMul;
uniform vec2 avScatterLengthLimits;
uniform float afDepthDiffMul;
uniform float afSkipEdgeLimit;

uniform vec2 avScreenSize;

//Far plane rectangle in view space: xy = left/bottom corner, zw = width/height
uniform vec4 avFarPlaneRect;
//SSAO texture coordinates to G-buffer coordinates
uniform vec2 avNormalCoordMul;

uniform sampler2DRect depthMap;
@define sampler_depthMap 0

uniform sampler2D scatterDisk;
@define sampler_scatterDisk 1

uniform sampler2DRect normalMap;
@define sampler_normalMap 2

////////////////////////////////////////////////////////
// Tweakables (all lengths are multiples of the sample disk radius)

//World radius (meters) of the sample disk when the scatter length is not clamped.
//= 2 * ScatterLengthMul(0.2) * tan(FOV / 2), with the default FOV of about 70 degrees.
const float kfSampleRadius = 0.28;

//Occluders further away than this are ignored. Fading starts at half of it.
const float kfRange = 2.0;

//The surface position is moved this far out along its normal, so it can not occlude itself.
const float kfNormalOffset = 0.05;

//Occluders closer than this angle to the surface plane (as a cosine) are ignored. Removes
//noise from bumpy surfaces and depth precision.
const float kfAngleBias = 0.1;

//Overall strength. Below 1.0 nothing gets fully black.
const float kfStrength = 0.7;

//How much of the hemisphere must be blocked for full occlusion. Less than a quarter of the
//samples face an occluder even in a tight corner, since half of them point away from it.
const float kfFullOcclusion = 0.3;

////////////////////////////////////////////////////////
// Helpers

//View space position of a point in the SSAO texture, from its linear depth (0-1 of the far plane)
vec3 GetViewPos(vec2 avCoord, float afDepth)
{
	vec2 vUv = avCoord / avScreenSize;
	return vec3(avFarPlaneRect.xy + vUv * avFarPlaneRect.zw, -afFarPlane) * afDepth;
}

//How much one sample occludes the surface: the cosine between the normal and the direction to
//the sample (so occluders in the surface plane count for nothing), faded out with distance.
float GetOcclusion(vec3 avPos, vec3 avNormal, vec2 avCoord, float afRangeStart, float afRangeEnd)
{
	float fDepth = texture2DRect(depthMap, avCoord).x;
	vec3 vDelta = GetViewPos(avCoord, fDepth) - avPos;

	float fDist = length(vDelta);
	float fCos = dot(vDelta, avNormal) / max(fDist, 0.0001);

	float fAmount = clamp((fCos - kfAngleBias) / (1.0 - kfAngleBias), 0.0, 1.0);
	return fAmount * (1.0 - smoothstep(afRangeStart, afRangeEnd, fDist));
}

void main()
{
	///////////////
	// This is the core depth that we compare to
	float fCoreDepth = texture2DRect(depthMap, gl_TexCoord[0].xy).x;
	float fCoreDist = max(fCoreDepth * afFarPlane, 0.001);

	//Have a max limit on the length, or else there will be major slowdowns when many objects are upfront.
	//Multiply with height (y) since width varies with aspect!
	//Also a min length to make stuff darker at a distance to avoid flickering.
	float fUnclampedLength = afScatterLengthMul / fCoreDist;
	float fScreenLength = clamp(fUnclampedLength, avScatterLengthLimits.x, avScatterLengthLimits.y);
	float fScatterLength = fScreenLength * avScreenSize.y;

	//World size of the disk. Follows the clamp: smaller close to the camera, bigger far away.
	float fRadius = kfSampleRadius * (fScreenLength / fUnclampedLength);
	float fRangeEnd = fRadius * kfRange * afSkipEdgeLimit;
	float fRangeStart = fRangeEnd * 0.5;

	///////////////
	// Surface position and normal (view space)
	vec4 vNormalVal = texture2DRect(normalMap, gl_TexCoord[0].xy * avNormalCoordMul);
	@ifdef Deferred_32bit
		vec3 vNormal = normalize(vNormalVal.xyz * 2.0 - 1.0);
	@else
		vec3 vNormal = normalize(vNormalVal.xyz);
	@endif

	vec3 vPos = GetViewPos(gl_TexCoord[0].xy, fCoreDepth) + vNormal * (fRadius * kfNormalOffset);

	vec2 vScreenScatterCoord = gl_FragCoord.xy * (1.0 / 4.0);	//4 = size of scatter texture, and this is to get a 1-1 pixel-texture usage.
	vScreenScatterCoord.y = fract(vScreenScatterCoord.y);	//Make sure the coord is in 0 - 1 range
	vScreenScatterCoord.y *= 1.0 / float($SampleNumDiv2);	//Access only first texture piece

	float fScatterDiskZ = 0.0;
	float fOccSum = 0.0;

	//////////////////////////////////////////
	// Go through the samples, 4 at a time!
	for(int i=0; i<$SampleNumDiv2 / 2; i++)
	{
		//Get the scatter coordinates (used to get the randomized postion for each sampling)
		//(Vanilla multiplied fScatterDiskZ by 4 here, which wrapped around to the first piece every time.)
		vec2 vScatterLookupCoord1 = vec2(vScreenScatterCoord.x, vScreenScatterCoord.y + fScatterDiskZ);
		vec4 vOffset1 = (texture2D(scatterDisk, vScatterLookupCoord1) * 2.0 - 1.0) * fScatterLength;

		//x-z and y-w are each others opposites
		fOccSum += GetOcclusion(vPos, vNormal, gl_TexCoord[0].xy + vOffset1.xy, fRangeStart, fRangeEnd);
		fOccSum += GetOcclusion(vPos, vNormal, gl_TexCoord[0].xy + vOffset1.zw, fRangeStart, fRangeEnd);
		fOccSum += GetOcclusion(vPos, vNormal, gl_TexCoord[0].xy - vOffset1.xy, fRangeStart, fRangeEnd);
		fOccSum += GetOcclusion(vPos, vNormal, gl_TexCoord[0].xy - vOffset1.zw, fRangeStart, fRangeEnd);

		//Next piece of the scatter texture (so new values are used on next iteration)
		fScatterDiskZ += (1.0 / float($SampleNumDiv2)) * 2.0;
	}

	//4 samples per iteration
	float fBlocked = fOccSum / float($SampleNumDiv2 * 2);
	float fOcc = 1.0 - clamp(fBlocked / kfFullOcclusion, 0.0, 1.0) * clamp(kfStrength * afDepthDiffMul, 0.0, 1.0);

	//Squaring makes sharper dark areas (same curve as vanilla).
	gl_FragColor.xyz = vec3(fOcc * fOcc);
}
