#version 450
#extension GL_ARB_shading_language_include : require

#include "gltf2_constants.glsl"
#include "shadow_cutout_material.glsl"

layout(location = 0) in vec2 inUV0;
layout(location = 1) in vec2 inUV1;
layout(location = 0) out vec2 outMoments;

#define MATERIAL_MODEL_SET 3

layout(std140, set = MATERIAL_MODEL_SET, binding = MATERIAL_BINDING) readonly buffer PbrMaterialUniforms
{
    DECLARE_PBR_MATERIAL_FIELDS
};
layout(set = MATERIAL_MODEL_SET, binding = MTL_TEX_BASE_COLOR_BINDING) uniform sampler2D u_BaseColorSampler;

vec2 applyUVTransform(vec2 uv, mat3 uvTransform)
{
    return (uvTransform * vec3(uv, 1.0)).xy;
}

void writeMoments()
{
    float depth = gl_FragCoord.z;
    float dx = dFdx(depth);
    float dy = dFdy(depth);
    float moment2 = depth * depth + 0.25 * (dx * dx + dy * dy);
    outMoments = vec2(depth, moment2);
}

void main()
{
    if (u_AlphaMode == ALPHAMODE_MASK) {
        vec2 uv = (u_BaseColorUVSet == 1) ? inUV1 : inUV0;
        uv = applyUVTransform(uv, u_BaseColorUVTransform);
        float alpha = u_BaseColorFactor.a;
        if (u_BaseColorTexIndex >= 0) {
            alpha *= texture(u_BaseColorSampler, uv).a;
        }
        if (alpha < u_AlphaCutoff) discard;
    }

    writeMoments();
}

#undef DECLARE_PBR_MATERIAL_FIELDS
