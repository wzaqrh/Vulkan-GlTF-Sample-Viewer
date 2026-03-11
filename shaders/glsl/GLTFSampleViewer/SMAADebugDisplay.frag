#version 450

layout(set = 0, binding = 0) uniform sampler2D u_Source;
layout(push_constant) uniform PushConstants
{
    vec4 framebufferSize;
    vec4 toneMapParams;
    ivec4 debugParams;
} u_PushConstants;

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec4 outColor;

const int DEBUG_SHADOW_MAP_CASCADE_0 = 134;
const int DEBUG_SHADOW_MAP_CASCADE_3 = 137;

void main()
{
    vec4 sourceColor = texture(u_Source, inUV);
    int debugChannel = u_PushConstants.debugParams.x;
    if (debugChannel >= DEBUG_SHADOW_MAP_CASCADE_0 && debugChannel <= DEBUG_SHADOW_MAP_CASCADE_3) {
        outColor = vec4(vec3(sourceColor.r), 1.0);
    }
    else {
        outColor = sourceColor;
    }
}
