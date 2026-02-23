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
/*
    float3 neighbours = SMAAGatherNeighbours(texcoord, offset, SMAATexturePass2D(predicationTex));
    float2 delta = abs(neighbours.xx - neighbours.yz);
    float2 edges = step(SMAA_PREDICATION_THRESHOLD, delta);
    return SMAA_PREDICATION_SCALE * SMAA_THRESHOLD * (1.0 - SMAA_PREDICATION_STRENGTH * edges);
*/
#define SMAA_PREDICATION 1
#define SMAA_THRESHOLD 0.1
#define SMAA_PREDICATION_THRESHOLD 0.01
#define SMAA_PREDICATION_SCALE 1.0//2.0
#define SMAA_PREDICATION_STRENGTH 0.8//0.4
#include "SMAA.h"

layout(set = 0, binding = 0) uniform sampler2D sourceTexture;
layout(set = 0, binding = 1) uniform sampler2D predicationTexture;

layout(location = 0) in vec2 inUV;
layout(location = 1) in vec4 inOffset[3];
layout(location = 0) out vec2 outFragColor;

void main()
{
	//vec2 color = SMAALumaEdgeDetectionPS(inUV, inOffset, sourceTexture, predicationTexture);
	vec2 color = SMAAColorEdgeDetectionPS(inUV, inOffset, sourceTexture, predicationTexture);
	outFragColor = color;
}
