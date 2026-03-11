#version 450
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_ARB_shading_language_include : require

#include "gltf2_constants.glsl"
#include "shadow_cutout_material.glsl"

layout(location = 0) in vec2 inUV0;
layout(location = 1) in vec2 inUV1;
layout(location = 2) flat in int inMaterialIndex;
layout(location = 0) out vec2 outMoments;

struct PbrMaterialUniforms
{
    DECLARE_PBR_MATERIAL_FIELDS
};

layout(std140, set = MATERIAL_MODEL_SET, binding = MATERIAL_BINDING) readonly buffer PbrMaterialArrayBuffer
{
    PbrMaterialUniforms u_MaterialArray[];
};
layout(set = MATERIAL_MODEL_SET, binding = GDR_TEXTURE_SRGB_ARRAY_BINDING) uniform sampler2D u_TextureSrgbArray[];

vec2 applyUVTransform(vec2 uv, mat3 uvTransform)
{
    return (uvTransform * vec3(uv, 1.0)).xy;
}

void main()
{
    int materialIndex = max(inMaterialIndex, 0);
    PbrMaterialUniforms materialInfo = u_MaterialArray[materialIndex];
    if (materialInfo.u_AlphaMode != ALPHAMODE_MASK) {
        float depthNoMask = gl_FragCoord.z;
        float dxNoMask = dFdx(depthNoMask);
        float dyNoMask = dFdy(depthNoMask);
        float moment2NoMask = depthNoMask * depthNoMask + 0.25 * (dxNoMask * dxNoMask + dyNoMask * dyNoMask);
        outMoments = vec2(depthNoMask, moment2NoMask);
        return;
    }

    vec2 uv = (materialInfo.u_BaseColorUVSet == 1) ? inUV1 : inUV0;
    uv = applyUVTransform(uv, materialInfo.u_BaseColorUVTransform);
    float alpha = materialInfo.u_BaseColorFactor.a;
    if (materialInfo.u_BaseColorTexIndex >= 0) {
        alpha *= texture(u_TextureSrgbArray[nonuniformEXT(uint(materialInfo.u_BaseColorTexIndex))], uv).a;
    }
    if (alpha < materialInfo.u_AlphaCutoff) discard;

    float depth = gl_FragCoord.z;
    float dx = dFdx(depth);
    float dy = dFdy(depth);
    float moment2 = depth * depth + 0.25 * (dx * dx + dy * dy);
    outMoments = vec2(depth, moment2);
}

#undef DECLARE_PBR_MATERIAL_FIELDS
