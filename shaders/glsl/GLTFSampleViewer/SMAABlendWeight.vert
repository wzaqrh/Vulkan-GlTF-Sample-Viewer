#version 450
#extension GL_ARB_shading_language_include : require

layout(push_constant) uniform PushConsts {  
    vec4 u_FramebufferSize;// (1/resx, 1/resy, resx, resy)
} pushConstants;

#define SMAA_RT_METRICS pushConstants.u_FramebufferSize
#define SMAA_GLSL_4
#define SMAA_PRESET_HIGH
#define SMAA_INCLUDE_VS 1
#define SMAA_INCLUDE_PS 0
#include "SMAA.h"

layout(location = 0) out vec2 outUV;
layout(location = 1) out vec2 outPixcoord;
layout(location = 2) out vec4 outOffset[3];

void main() 
{
    vec2 positions[3] = vec2[3](
        vec2(-1.0, -1.0),
        vec2(3.0, -1.0),
        vec2(-1.0, 3.0)
    );
    vec2 inPos = positions[gl_VertexIndex];
    vec2 inUV = vec2((inPos + 1.0) / 2.0);
    outUV = inUV;
    
	SMAABlendingWeightCalculationVS(inUV, outPixcoord, outOffset);
    gl_Position = vec4(inPos, 0.0, 1.0);
}
