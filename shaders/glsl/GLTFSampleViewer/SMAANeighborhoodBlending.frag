#version 450
#extension GL_ARB_shading_language_include : require

layout(push_constant) uniform PushConsts {  
    vec4 u_FramebufferSize;
    vec4 u_ToneMapParams;
} pushConstants;

#define SMAA_RT_METRICS pushConstants.u_FramebufferSize
#define SMAA_GLSL_4
#define SMAA_PRESET_HIGH
#define SMAA_INCLUDE_VS 0
#define SMAA_INCLUDE_PS 1
#include "SMAA.h"

layout(set = 0, binding = 0) uniform sampler2D colorTexture;
layout(set = 0, binding = 1) uniform sampler2D blendTexture;

layout(location = 0) in vec2 inUV;
layout(location = 1) in vec4 inOffset;
layout(location = 0) out vec4 outFragColor;

#include "tonemapping.glsl"

void main()
{
	vec4 color = SMAANeighborhoodBlendingPS(inUV, inOffset, colorTexture, blendTexture);
    int toneMapMode = int(pushConstants.u_ToneMapParams.y + 0.5);
    float exposure = pushConstants.u_ToneMapParams.x;
    color.rgb = toneMapWithExposure(color.rgb, exposure, toneMapMode);
	outFragColor = color;
}
