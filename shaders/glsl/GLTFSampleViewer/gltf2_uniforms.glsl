/****** attributes *****/
layout (location = 0) in vec3 v_Position;
layout (location = 1) in vec2 v_texcoord_0;
layout (location = 2) in vec2 v_texcoord_1;
#ifdef HAS_COLOR_0_VEC4
layout (location = 3) in vec4 v_Color;
#endif
#ifdef HAS_NORMAL_VEC3
#ifdef HAS_TANGENT_VEC4
layout (location = 4) in mat3 v_TBN;
#else
layout (location = 4) in vec3 v_Normal;
#endif
#endif

#define DECLARE_PBR_MATERIAL_FIELDS \
    int u_BaseColorUVSet; \
    int u_NormalUVSet; \
    int u_MetallicRoughnessUVSet; \
    int u_SheenColorUVSet; \
    int u_SheenRoughnessUVSet; \
    int u_ClearcoatUVSet; \
    int u_ClearcoatRoughnessUVSet; \
    int u_ClearcoatNormalUVSet; \
    int u_OcclusionUVSet; \
    int u_EmissiveUVSet; \
    int u_TransmissionUVSet; \
    int u_ThicknessUVSet; \
    int u_IridescenceUVSet; \
    int u_IridescenceThicknessUVSet; \
    int u_DiffuseTransmissionUVSet; \
    int u_DiffuseTransmissionColorUVSet; \
    int u_AnisotropyUVSet; \
    int u_SpecularUVSet; \
    int u_SpecularColorUVSet; \
    int u_BaseColorTexIndex; \
    int u_NormalTexIndex; \
    int u_MetallicRoughnessTexIndex; \
    int u_SheenColorTexIndex; \
    int u_SheenRoughnessTexIndex; \
    int u_ClearcoatTexIndex; \
    int u_ClearcoatRoughnessTexIndex; \
    int u_ClearcoatNormalTexIndex; \
    int u_OcclusionTexIndex; \
    int u_EmissiveTexIndex; \
    int u_TransmissionTexIndex; \
    int u_ThicknessTexIndex; \
    int u_IridescenceTexIndex; \
    int u_IridescenceThicknessTexIndex; \
    int u_DiffuseTransmissionTexIndex; \
    int u_DiffuseTransmissionColorTexIndex; \
    int u_AnisotropyTexIndex; \
    int u_SpecularTexIndex; \
    int u_SpecularColorTexIndex; \
    int u_TexIndexPadding_0; \
    int u_TexIndexPadding_1; \
    int u_TexIndexPadding_2; \
    float u_Ior; \
    float u_AlphaCutoff; \
    float u_NormalScale; \
    mat3 u_BaseColorUVTransform; \
    mat3 u_NormalUVTransform; \
    mat3 u_MetallicRoughnessUVTransform; \
    mat3 u_SheenColorUVTransform; \
    mat3 u_SheenRoughnessUVTransform; \
    mat3 u_ClearcoatUVTransform; \
    mat3 u_ClearcoatRoughnessUVTransform; \
    mat3 u_ClearcoatNormalUVTransform; \
    mat3 u_OcclusionUVTransform; \
    mat3 u_EmissiveUVTransform; \
    mat3 u_TransmissionUVTransform; \
    mat3 u_ThicknessUVTransform; \
    mat3 u_IridescenceUVTransform; \
    mat3 u_IridescenceThicknessUVTransform; \
    mat3 u_DiffuseTransmissionUVTransform; \
    mat3 u_DiffuseTransmissionColorUVTransform; \
    mat3 u_AnisotropyUVTransform; \
    mat3 u_SpecularUVTransform; \
    mat3 u_SpecularColorUVTransform; \
    vec4 u_BaseColorFactor; \
    vec3 u_Anisotropy; \
    float u_Dispersion; \
    vec3 u_DiffuseTransmissionColorFactor; \
    float u_DiffuseTransmissionFactor; \
    float u_IridescenceIor; \
    float u_IridescenceThicknessMinimum; \
    float u_IridescenceThicknessMaximum; \
    float u_IridescenceFactor; \
    vec3 u_AttenuationColor; \
    float u_AttenuationDistance; \
    float u_ThicknessFactor; \
    float u_TransmissionFactor; \
    float u_RoughnessFactor; \
    float u_MetallicFactor; \
    vec3 u_EmissiveFactor; \
    float u_EmissiveStrength; \
    float u_OcclusionStrength; \
    float u_ClearcoatNormalScale; \
    float u_ClearcoatRoughnessFactor; \
    float u_ClearcoatFactor; \
    vec3 u_SheenColorFactor; \
    float u_SheenRoughnessFactor; \
    vec3 u_SpecularColorFactor; \
    float u_SpecularFactor; \
    int u_AlphaMode; \
    int u_mtl_padding_0; \
    int u_mtl_padding_1; \
    int u_mtl_padding_2;

#if defined(GDR_INDIRECT)
struct PbrMaterialUniforms
{
	DECLARE_PBR_MATERIAL_FIELDS
};
layout(std140, set = MATERIAL_SET, binding = MATERIAL_BINDING) readonly buffer PbrMaterialArrayBuffer
{
	PbrMaterialUniforms u_MaterialArray[];
};
layout(set = MATERIAL_SET, binding = GDR_TEXTURE_SRGB_ARRAY_BINDING) uniform sampler2D u_TextureSrgbArray[];
layout(set = MATERIAL_SET, binding = GDR_TEXTURE_LINEAR_ARRAY_BINDING) uniform sampler2D u_TextureLinearArray[];
#include "gdr_structs.glsl"
layout(std430, set = MATERIAL_SET, binding = GDR_PRIMITIVE_ARRAY_BINDING) readonly buffer PrimitiveArrayBuffer
{
	PrimitiveGpu u_PrimitiveArray[];
};
layout(std430, set = MATERIAL_SET, binding = GDR_INSTANCE_ARRAY_BINDING) readonly buffer InstanceArrayBuffer
{
	InstanceGpu u_InstanceArray[];
};
#else
layout(std140, set = MATERIAL_SET, binding = MATERIAL_BINDING) readonly buffer PbrMaterialUniforms
{
	DECLARE_PBR_MATERIAL_FIELDS
};
layout(set = MATERIAL_SET, binding = MTL_TEX_BASE_COLOR_BINDING) uniform sampler2D u_BaseColorSampler; 
layout(set = MATERIAL_SET, binding = MTL_TEX_NORMAL_BINDING) uniform sampler2D u_NormalSampler;
layout(set = MATERIAL_SET, binding = MTL_TEX_METALLIC_ROUGHNESS_BINDING) uniform sampler2D u_MetallicRoughnessSampler; 
layout(set = MATERIAL_SET, binding = MTL_TEX_SHEEN_COLOR_BINDING) uniform sampler2D u_SheenColorSampler; 
layout(set = MATERIAL_SET, binding = MTL_TEX_SHEEN_ROUGHNESS_BINDING) uniform sampler2D u_SheenRoughnessSampler;
layout(set = MATERIAL_SET, binding = MTL_TEX_CLEARCOAT_BINDING) uniform sampler2D u_ClearcoatSampler;
layout(set = MATERIAL_SET, binding = MTL_TEX_CLEARCOAT_ROUGHNESS_BINDING) uniform sampler2D u_ClearcoatRoughnessSampler; 
layout(set = MATERIAL_SET, binding = MTL_TEX_CLEARCOAT_NORMAL_BINDING) uniform sampler2D u_ClearcoatNormalSampler;
layout(set = MATERIAL_SET, binding = MTL_TEX_OCCLUSION_BINDING) uniform sampler2D u_OcclusionSampler;
layout(set = MATERIAL_SET, binding = MTL_TEX_EMISSIVE_BINDING) uniform sampler2D u_EmissiveSampler;
layout(set = MATERIAL_SET, binding = MTL_TEX_TRANSMISSION_BINDING) uniform sampler2D u_TransmissionSampler;
layout(set = MATERIAL_SET, binding = MTL_TEX_THICKNESS_BINDING) uniform sampler2D u_ThicknessSampler;
layout(set = MATERIAL_SET, binding = MTL_TEX_IRIDESCENE_BINDING) uniform sampler2D u_IridescenceSampler;
layout(set = MATERIAL_SET, binding = MTL_TEX_IRIDESCENE_THICKNESS_BINDING) uniform sampler2D u_IridescenceThicknessSampler;
layout(set = MATERIAL_SET, binding = MTL_TEX_DIFFUSE_TRANSIMISSION_BINDING) uniform sampler2D u_DiffuseTransmissionSampler;
layout(set = MATERIAL_SET, binding = MTL_TEX_DIFFUSE_TRANSIMISSION_COLOR_BINDING) uniform sampler2D u_DiffuseTransmissionColorSampler;
layout(set = MATERIAL_SET, binding = MTL_TEX_ANISOTROPY_BINDING) uniform sampler2D u_AnisotropySampler;
layout(set = MATERIAL_SET, binding = MTL_TEX_SPECULAR_BINDING) uniform sampler2D u_SpecularSampler;
layout(set = MATERIAL_SET, binding = MTL_TEX_SPECULAR_COLOR_BINDING) uniform sampler2D u_SpecularColorSampler;
#endif

#include "gltf2_gdr_alias.glsl"
#undef DECLARE_PBR_MATERIAL_FIELDS

//#define HAS_DIFFUSE_MAP
//#define HAS_SPECULAR_MAP
//#define HAS_SPECULAR_COLOR_MAP
//#define HAS_SPECULAR_GLOSSINESS_MAP
#define IS_VALID_UV_SET(uvSet) (((uvSet) == 0) || ((uvSet) == 1))
#define HAS_BASE_COLOR_MAP IS_VALID_UV_SET(u_BaseColorUVSet)
#define HAS_NORMAL_MAP IS_VALID_UV_SET(u_NormalUVSet)
#define HAS_METALLIC_ROUGHNESS_MAP IS_VALID_UV_SET(u_MetallicRoughnessUVSet)
#define HAS_SHEEN_COLOR_MAP IS_VALID_UV_SET(u_SheenColorUVSet)
#define HAS_SHEEN_ROUGHNESS_MAP IS_VALID_UV_SET(u_SheenRoughnessUVSet)
#define HAS_CLEARCOAT_MAP IS_VALID_UV_SET(u_ClearcoatUVSet)
#define HAS_CLEARCOAT_ROUGHNESS_MAP IS_VALID_UV_SET(u_ClearcoatRoughnessUVSet)
#define HAS_CLEARCOAT_NORMAL_MAP IS_VALID_UV_SET(u_ClearcoatNormalUVSet)
#define HAS_OCCLUSION_MAP IS_VALID_UV_SET(u_OcclusionUVSet)
#define HAS_EMISSIVE_MAP IS_VALID_UV_SET(u_EmissiveUVSet)
#define HAS_TRANSMISSION_MAP IS_VALID_UV_SET(u_TransmissionUVSet)
#define HAS_THICKNESS_MAP IS_VALID_UV_SET(u_ThicknessUVSet)
#define HAS_IRIDESCENCE_MAP IS_VALID_UV_SET(u_IridescenceUVSet)
#define HAS_IRIDESCENCE_THICKNESS_MAP IS_VALID_UV_SET(u_IridescenceThicknessUVSet)
#define HAS_DIFFUSE_TRANSMISSION_MAP IS_VALID_UV_SET(u_DiffuseTransmissionUVSet)
#define HAS_DIFFUSE_TRANSMISSION_COLOR_MAP IS_VALID_UV_SET(u_DiffuseTransmissionColorUVSet)
#define HAS_ANISOTROPY_MAP IS_VALID_UV_SET(u_AnisotropyUVSet)
#define HAS_SPECULAR_MAP IS_VALID_UV_SET(u_SpecularUVSet)
#define HAS_SPECULAR_COLOR_MAP IS_VALID_UV_SET(u_SpecularColorUVSet)

//#define MATERIAL_UNLIT
//#define MATERIAL_SPECULARGLOSSINESS
#define MATERIAL_SPECULAR
#define MATERIAL_IOR
#define MATERIAL_METALLICROUGHNESS (u_MetallicRoughnessUVSet >= -1)
#define MATERIAL_SHEEN (u_SheenColorUVSet >= -1)
#define MATERIAL_CLEARCOAT (u_ClearcoatUVSet >= -1)
#define MATERIAL_TRANSMISSION (u_TransmissionUVSet >= -1)
#define MATERIAL_VOLUME (u_ThicknessUVSet >= -1)
#define MATERIAL_IRIDESCENCE (u_IridescenceUVSet >= -1)
#define MATERIAL_DIFFUSE_TRANSMISSION (u_DiffuseTransmissionUVSet >= -1)
#define MATERIAL_ANISOTROPY (u_AnisotropyUVSet >= -1)
#define MATERIAL_DISPERSION (u_Dispersion != 0.0)
#define MATERIAL_EMISSIVE_STRENGTH (u_EmissiveStrength != 1.0)

//#define HAS_DIFFUSE_UV_TRANSFORM
#define HAS_SPECULAR_UV_TRANSFORM
#define HAS_SPECULARCOLOR_UV_TRANSFORM
#define HAS_BASECOLOR_UV_TRANSFORM
#define HAS_NORMAL_UV_TRANSFORM
#define HAS_METALLICROUGHNESS_UV_TRANSFORM
#define HAS_SHEENCOLOR_UV_TRANSFORM
#define HAS_SHEENROUGHNESS_UV_TRANSFORM
#define HAS_CLEARCOAT_UV_TRANSFORM
#define HAS_CLEARCOATROUGHNESS_UV_TRANSFORM
#define HAS_CLEARCOATNORMAL_UV_TRANSFORM
#define HAS_TRANSMISSION_UV_TRANSFORM
#define HAS_THICKNESS_UV_TRANSFORM
#define HAS_OCCLUSION_UV_TRANSFORM
#define HAS_EMISSIVE_UV_TRANSFORM
#define HAS_IRIDESCENCE_UV_TRANSFORM
#define HAS_IRIDESCENCETHICKNESS_UV_TRANSFORM
#define HAS_DIFFUSETRANSMISSION_UV_TRANSFORM
#define HAS_DIFFUSETRANSMISSIONCOLOR_UV_TRANSFORM
#define HAS_ANISOTROPY_UV_TRANSFORM

layout(push_constant) uniform PushConsts {
	mat4 u_ModelMatrix;
} pushConstants;

layout(std140, set = CAMERA_SET, binding = CAMERA_BINDING) uniform CameraUniforms 
{
    mat4 u_ViewMatrix;
    mat4 u_ProjectionMatrix;
    vec3 u_Camera;
    float u_Exposure;
};

struct Light
{
    vec3 direction;
    float range;

    vec3 color;
    float intensity;

    vec3 position;
    float innerConeCos;

    float outerConeCos;
    int type;
	int padding_0;
	int padding_1;    
};
#if !defined LIGHT_COUNT
#define LIGHT_COUNT 4
#endif
layout(std430, set = LIGHT_SET, binding = LIGHT_BINDING) readonly buffer LightUniforms 
{
	Light u_Lights[LIGHT_COUNT];
	int u_LightCount;
	int u_ShadowEnabled;
	int u_ShadowCascadeCount;
	int u_ShadowPcfQuality;

	float u_ShadowCascadeBlend;
	float u_ShadowBias;
	float u_ShadowNormalBias;
	float u_ShadowPcfRadius;

	float u_ShadowRpdb;
	float u_ShadowMaxDistance;
	float u_ShadowSplitLambda;
	float u_ShadowVsmMinVariance;

	float u_ShadowVsmLightBleedReduction;
	float u_ShadowPadding_0;
	float u_ShadowPadding_1;
	float u_ShadowPadding_2;

	vec4 u_ShadowCascadeSplits;
	vec4 u_ShadowCascadeBiasScale;
	mat4 u_ShadowViewProjection[SHADOW_CASCADE_MAX];
};
layout(set = LIGHT_SET, binding = LIGHT_SHADOWMAP_BINDING) uniform sampler2DArray u_ShadowSampler;

layout(std140, set = ENVIROMENT_SET, binding = ENVIROMENT_BINDING) uniform EnviromentUniforms 
{
    ivec2 u_TransmissionFramebufferSize;
    int u_MipCount;
    float u_EnvIntensity;
    
    float u_EnvBlurNormalized;
    float u_env_padding_1;
    float u_env_padding_2;
    float u_env_padding_3;
    
    mat3 u_EnvRotation;
};
layout(set = ENVIROMENT_SET, binding = ENV_TEX_GGX_ENV_BIDING) uniform samplerCube u_GGXEnvSampler;
layout(set = ENVIROMENT_SET, binding = ENV_TEX_GGX_LUT_BIDING) uniform sampler2D u_GGXLUT;
layout(set = ENVIROMENT_SET, binding = ENV_TEX_LAMBERT_ENV_BIDING) uniform samplerCube u_LambertianEnvSampler;
layout(set = ENVIROMENT_SET, binding = ENV_TEX_CHARLIE_ENV_BIDING) uniform samplerCube u_CharlieEnvSampler;
layout(set = ENVIROMENT_SET, binding = ENV_TEX_CHARLIE_LUT_BIDING) uniform sampler2D u_CharlieLUT;
layout(set = ENVIROMENT_SET, binding = ENV_TEX_SHEEN_ELUT_BIDING) uniform sampler2D u_SheenELUT;
layout(set = ENVIROMENT_SET, binding = ENV_TEX_TRANSMISSION_FRAMEBUFFER_BIDING) uniform sampler2D u_TransmissionFramebufferSampler;

/***** output *****/
layout(location = 0) out vec4 g_finalColor;

/***** functions *****/
struct MaterialInfo
{
    float ior;
    float perceptualRoughness;      // roughness value, as authored by the model creator (input to shader)
    vec3 f0_dielectric;

    float alphaRoughness;           // roughness mapped to a more linear change in the roughness (proposed by [2])

    float fresnel_w;

    vec3 f90;                       // reflectance color at grazing angle
    vec3 f90_dielectric;
    float metallic;

    vec3 baseColor;

    float sheenRoughnessFactor;
    vec3 sheenColorFactor;

    vec3 clearcoatF0;
    vec3 clearcoatF90;
    float clearcoatFactor;
    vec3 clearcoatNormal;
    float clearcoatRoughness;

    // KHR_materials_specular 
    float specularWeight; // product of specularFactor and specularTexture.a
    vec3 specularColorFactor;

    float transmissionFactor;

    float thickness;
    vec3 attenuationColor;
    float attenuationDistance;

    // KHR_materials_iridescence 
    float iridescenceFactor;
    float iridescenceIor;
    float iridescenceThickness;

    float diffuseTransmissionFactor;
    vec3 diffuseTransmissionColorFactor;

    // KHR_materials_anisotropy
    vec3 anisotropicT;
    vec3 anisotropicB;
    float anisotropyStrength;

    // KHR_materials_dispersion
    float dispersion;
};
MaterialInfo initMaterialInfo()
{
	MaterialInfo m;
    m.ior = 1.5;
    m.perceptualRoughness = 0;      // roughness value, as authored by the model creator (input to shader)
    m.f0_dielectric = vec3(0);

    m.alphaRoughness = 0;           // roughness mapped to a more linear change in the roughness (proposed by [2])

    m.fresnel_w = 0;

    m.f90 = vec3(1);                       // reflectance color at grazing angle
    m.f90_dielectric = vec3(1);
    m.metallic = 0;

    m.baseColor = vec3(1);

    m.sheenRoughnessFactor = 0;
    m.sheenColorFactor = vec3(0);

    m.clearcoatF0 = vec3(1);
    m.clearcoatF90 = vec3(1);
    m.clearcoatFactor = 0;
    m.clearcoatNormal = vec3(0);
    m.clearcoatRoughness = 0;

    //KHR_materials_specular 
    m.specularWeight = 1; // product of specularFactor and specularTexture.a
    m.specularColorFactor = vec3(1);

    m.transmissionFactor = 0;

    m.thickness = 0;
    m.attenuationColor = vec3(1);
    m.attenuationDistance = 0;

    //KHR_materials_iridescence
    m.iridescenceFactor = 0;
    m.iridescenceIor = 0;
    m.iridescenceThickness = 0;

    m.diffuseTransmissionFactor = 0;
    m.diffuseTransmissionColorFactor = vec3(1);

    //KHR_materials_anisotropy
    m.anisotropicT = vec3(0);
    m.anisotropicB = vec3(0);
    m.anisotropyStrength = 0;

    //KHR_materials_dispersion
	m.dispersion = 0;
	return m;
}

