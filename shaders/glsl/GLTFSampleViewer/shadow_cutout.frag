#version 450
#extension GL_ARB_shading_language_include : require

#include "gltf2_constants.glsl"

layout(location = 0) in vec2 inUV0;
layout(location = 1) in vec2 inUV1;
layout(location = 0) out vec2 outMoments;

#define MATERIAL_MODEL_SET 3
#define DECLARE_PBR_MATERIAL_FIELDS     int u_BaseColorUVSet;     int u_NormalUVSet;     int u_MetallicRoughnessUVSet;     int u_SheenColorUVSet;     int u_SheenRoughnessUVSet;     int u_ClearcoatUVSet;     int u_ClearcoatRoughnessUVSet;     int u_ClearcoatNormalUVSet;     int u_OcclusionUVSet;     int u_EmissiveUVSet;     int u_TransmissionUVSet;     int u_ThicknessUVSet;     int u_IridescenceUVSet;     int u_IridescenceThicknessUVSet;     int u_DiffuseTransmissionUVSet;     int u_DiffuseTransmissionColorUVSet;     int u_AnisotropyUVSet;     int u_BaseColorTexIndex;     int u_NormalTexIndex;     int u_MetallicRoughnessTexIndex;     int u_SheenColorTexIndex;     int u_SheenRoughnessTexIndex;     int u_ClearcoatTexIndex;     int u_ClearcoatRoughnessTexIndex;     int u_ClearcoatNormalTexIndex;     int u_OcclusionTexIndex;     int u_EmissiveTexIndex;     int u_TransmissionTexIndex;     int u_ThicknessTexIndex;     int u_IridescenceTexIndex;     int u_IridescenceThicknessTexIndex;     int u_DiffuseTransmissionTexIndex;     int u_DiffuseTransmissionColorTexIndex;     int u_AnisotropyTexIndex;     int u_TexIndexPadding_0;     int u_TexIndexPadding_1;     int u_TexIndexPadding_2;     float u_Ior;     float u_AlphaCutoff;     float u_NormalScale;     mat3 u_BaseColorUVTransform;     mat3 u_NormalUVTransform;     mat3 u_MetallicRoughnessUVTransform;     mat3 u_SheenColorUVTransform;     mat3 u_SheenRoughnessUVTransform;     mat3 u_ClearcoatUVTransform;     mat3 u_ClearcoatRoughnessUVTransform;     mat3 u_ClearcoatNormalUVTransform;     mat3 u_OcclusionUVTransform;     mat3 u_EmissiveUVTransform;     mat3 u_TransmissionUVTransform;     mat3 u_ThicknessUVTransform;     mat3 u_IridescenceUVTransform;     mat3 u_IridescenceThicknessUVTransform;     mat3 u_DiffuseTransmissionUVTransform;     mat3 u_DiffuseTransmissionColorUVTransform;     mat3 u_AnisotropyUVTransform;     vec4 u_BaseColorFactor;     vec3 u_Anisotropy;     float u_Dispersion;     vec3 u_DiffuseTransmissionColorFactor;     float u_DiffuseTransmissionFactor;     float u_IridescenceIor;     float u_IridescenceThicknessMinimum;     float u_IridescenceThicknessMaximum;     float u_IridescenceFactor;     vec3 u_AttenuationColor;     float u_AttenuationDistance;     float u_ThicknessFactor;     float u_TransmissionFactor;     float u_RoughnessFactor;     float u_MetallicFactor;     vec3 u_EmissiveFactor;     float u_EmissiveStrength;     float u_OcclusionStrength;     float u_ClearcoatNormalScale;     float u_ClearcoatRoughnessFactor;     float u_ClearcoatFactor;     vec3 u_SheenColorFactor;     float u_SheenRoughnessFactor;     int u_AlphaMode;     int u_mtl_padding_0;     int u_mtl_padding_1;     int u_mtl_padding_2;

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
