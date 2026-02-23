#version 450
#extension GL_ARB_shading_language_include : require

layout(push_constant) uniform PushConsts {  
    vec4 u_FramebufferSize;// (1/resx, 1/resy, resx, resy)
} pushConstants;

#define SMAA_RT_METRICS pushConstants.u_FramebufferSize
#define SMAA_GLSL_4
#define SMAA_PRESET_HIGH
#define SMAA_INCLUDE_VS 0
#define SMAA_INCLUDE_PS 1
#include "SMAA.h"

layout(set = 0, binding = 0) uniform sampler2D edgesTexture;
layout(set = 0, binding = 1) uniform sampler2D areaTexture;
layout(set = 0, binding = 2) uniform sampler2D searchTexture;

layout(location = 0) in vec2 inUV;
layout(location = 1) in vec2 inPixcoord;
layout(location = 2) in vec4 inOffset[3];
layout(location = 0) out vec4 outFragColor;

void main()
{
	vec4 color = SMAABlendingWeightCalculationPS(inUV, inPixcoord, inOffset, edgesTexture, areaTexture, searchTexture, vec4(0.0));
	outFragColor = color;
}
