
layout(constant_id = 0) const int TONEMAP = 1;
#define TONEMAP_KHR_PBR_NEUTRAL 0
#define TONEMAP_ACES_HILL_EXPOSURE_BOOST 1
#define TONEMAP_ACES_NARKOWICZ 2
#define TONEMAP_ACES_HILL 3
#define TONEMAP_LINEAR 4

const float GAMMA = 2.2;
const float INV_GAMMA = 1.0 / GAMMA;
// sRGB => XYZ => D65_2_D60 => AP1 => RRT_SAT
const mat3 ACESInputMat = mat3
(
    0.59719, 0.07600, 0.02840,
    0.35458, 0.90834, 0.13383,
    0.04823, 0.01566, 0.83777
);
// ODT_SAT => XYZ => D60_2_D65 => sRGB
const mat3 ACESOutputMat = mat3
(
    1.60475, -0.10208, -0.00327,
    -0.53108,  1.10813, -0.07276,
    -0.07367, -0.00605,  1.07602
);
// linear to sRGB approximation
// see http://chilliant.blogspot.com/2012/08/srgb-approximations-for-hlsl.html
vec3 linearTosRGB(vec3 color)
{
    return pow(color, vec3(INV_GAMMA));
}
// sRGB to linear approximation
// see http://chilliant.blogspot.com/2012/08/srgb-approximations-for-hlsl.html
vec3 sRGBToLinear(vec3 srgbIn)
{
    return vec3(pow(srgbIn.xyz, vec3(GAMMA)));
}
vec4 sRGBToLinear(vec4 srgbIn)
{
    return vec4(sRGBToLinear(srgbIn.xyz), srgbIn.w);
}
// ACES tone map (faster approximation)
// see: https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/
vec3 toneMapACES_Narkowicz(vec3 color)
{
    const float A = 2.51;
    const float B = 0.03;
    const float C = 2.43;
    const float D = 0.59;
    const float E = 0.14;
    return clamp((color * (A * color + B)) / (color * (C * color + D) + E), 0.0, 1.0);
}
// ACES filmic tone map approximation
// see https://github.com/TheRealMJP/BakingLab/blob/master/BakingLab/ACES.hlsl
vec3 RRTAndODTFit(vec3 color)
{
    vec3 a = color * (color + 0.0245786) - 0.000090537;
    vec3 b = color * (0.983729 * color + 0.4329510) + 0.238081;
    return a / b;
}
// tone mapping
vec3 toneMapACES_Hill(vec3 color)
{
    color = ACESInputMat * color;

    // Apply RRT and ODT
    color = RRTAndODTFit(color);

    color = ACESOutputMat * color;

    // Clamp to [0, 1]
    color = clamp(color, 0.0, 1.0);

    return color;
}
// Khronos PBR neutral tone mapping
#ifdef TONEMAP_KHR_PBR_NEUTRAL
vec3 toneMap_KhronosPbrNeutral( vec3 color )
{
    const float startCompression = 0.8 - 0.04;
    const float desaturation = 0.15;

    float x = min(color.r, min(color.g, color.b));
    float offset = x < 0.08 ? x - 6.25 * x * x : 0.04;
    color -= offset;

    float peak = max(color.r, max(color.g, color.b));
    if (peak < startCompression) return color;

    const float d = 1. - startCompression;
    float newPeak = 1. - d * d / (peak + d - startCompression);
    color *= newPeak / peak;

    float g = 1. - 1. / (desaturation * (peak - newPeak) + 1.);
    return mix(color, newPeak * vec3(1, 1, 1), g);
}
#endif
vec3 toneMap(vec3 color)
{
	if (TONEMAP == TONEMAP_ACES_NARKOWICZ)
	{
		color = toneMapACES_Narkowicz(color);
	}
	else if (TONEMAP == TONEMAP_ACES_HILL)
	{
		color = toneMapACES_Hill(color);
	}
	else if (TONEMAP == TONEMAP_ACES_HILL_EXPOSURE_BOOST)
	{
		// boost exposure as discussed in https://github.com/mrdoob/three.js/pull/19621
		// this factor is based on the exposure correction of Krzysztof Narkowicz in his
		// implemetation of ACES tone mapping
		color /= 0.6;
		color = toneMapACES_Hill(color);
	}
	else if (TONEMAP == TONEMAP_KHR_PBR_NEUTRAL)
	{
		color = toneMap_KhronosPbrNeutral(color);
	}
    return linearTosRGB(color);
}

float clampedDot(vec3 x, vec3 y)
{
	return clamp(dot(x, y), 0.0, 1.0);
}
float max3(vec3 v)
{
	return max(max(v.x, v.y), v.z);
}
float sq(float t)
{
    return t * t;
}
vec2 sq(vec2 t)
{
    return t * t;
}
vec3 sq(vec3 t)
{
    return t * t;
}
vec3 rgb_mix(vec3 base, vec3 layer, vec3 rgb_alpha)
{
    float rgb_alpha_max = max(rgb_alpha.r, max(rgb_alpha.g, rgb_alpha.b));
    return (1.0 - rgb_alpha_max) * base + rgb_alpha * layer;
}
#define M_PI 3.141592653589793

#define DEBUG_NONE 0
#define DEBUG_DIFFUSE 1
#define DEBUG_UV_0 10
#define DEBUG_UV_1 11

#define DEBUG_NORMAL_TEXTURE 20
#define DEBUG_GEOMETRY_NORMAL 21
#define DEBUG_GEOMETRY_TANGENT 22
#define DEBUG_GEOMETRY_BITANGENT 23
#define DEBUG_SHADING_NORMAL 24

#define DEBUG_ALPHA 30
#define DEBUG_OCCLUSION 31
#define DEBUG_EMISSIVE 32

#define DEBUG_METALLIC 40
#define DEBUG_ROUGHNESS 41
#define DEBUG_BASE_COLOR 42

#define DEBUG_CLEARCOAT_FACTOR 50
#define DEBUG_CLEARCOAT_ROUGHNESS 51
#define DEBUG_CLEARCOAT_NORMAL 52

#define DEBUG_SHEEN_COLOR 60
#define DEBUG_SHEEN_ROUGHNESS 61
 
#define DEBUG_TRANSMISSION_FACTOR 70
#define DEBUG_VOLUME_THICKNESS 71

#define DEBUG_IRIDESCENCE_FACTOR 80
#define DEBUG_IRIDESCENCE_THICKNESS 81

#define DEBUG_ANISOTROPIC_STRENGTH 90
#define DEBUG_ANISOTROPIC_DIRECTION 91

#define DEBUG_DIFFUSE_TRANSMISSION_FACTOR 100
#define DEBUG_DIFFUSE_TRANSMISSION_COLOR_FACTOR 101
    
#define DEBUG_IBL_DIFFUSE 110
#define DEBUG_IBL_SPECULAR_TRANSMISSION 111
#define DEBUG_IBL_SPECULAR_METAL 112
#define DEBUG_IBL_SPECULAR_DIELECTRIC 113
#define DEBUG_IBL_BRDF_METAL 114
#define DEBUG_IBL_BRDF_DIELECTRIC 115
#define DEBUG_IBL_BRDF_CLEARCOAT 116
#define DEBUG_IBL_SHEEN 117
#define DEBUG_IBL_SHEEN_LIGHT 118
#define DEBUG_IBL_SHEEN_BRDF_POINT 119
#define DEBUG_IBL_SHEEN_BRDF 120

#define DEBUG_VECTOR_V 130
#define DEBUG_VECTOR_L 131
#define DEBUG_SHADOW_CASCADE 132

#define SHADOW_MODE_NONE 0
#define SHADOW_MODE_PCF 1
#define SHADOW_MODE_VSM 2
#define SHADOW_PCF_QUALITY_LOW 0
#define SHADOW_PCF_QUALITY_MEDIUM 1
#define SHADOW_PCF_QUALITY_HIGH 2
#define SHADOW_CASCADE_MAX 4

#define FIRST_SET 0
#define ENVIROMENT_SET 0
#define CAMERA_SET 1
#define LIGHT_SET 2
#define MATERIAL_SET 3
#define MODEL_SET 4
#define LAST_SET 4
#define SET_COUNT (LAST_SET - FIRST_SET + 1)

#define MATERIAL_BINDING 0
#define MATERIAL_TEXTURE_FIRST_BINDING 8
#define MTL_TEX_BASE_COLOR_BINDING 8
#define MTL_TEX_NORMAL_BINDING 9
#define MTL_TEX_METALLIC_ROUGHNESS_BINDING 10
#define MTL_TEX_SHEEN_COLOR_BINDING 11
#define MTL_TEX_SHEEN_ROUGHNESS_BINDING 12
#define MTL_TEX_CLEARCOAT_BINDING 13
#define MTL_TEX_CLEARCOAT_ROUGHNESS_BINDING 14
#define MTL_TEX_CLEARCOAT_NORMAL_BINDING 15
#define MTL_TEX_OCCLUSION_BINDING 16
#define MTL_TEX_EMISSIVE_BINDING 17
#define MTL_TEX_TRANSMISSION_BINDING 18
#define MTL_TEX_THICKNESS_BINDING 19
#define MTL_TEX_IRIDESCENE_BINDING 20
#define MTL_TEX_IRIDESCENE_THICKNESS_BINDING 21
#define MTL_TEX_DIFFUSE_TRANSIMISSION_BINDING 22
#define MTL_TEX_DIFFUSE_TRANSIMISSION_COLOR_BINDING 23
#define MTL_TEX_ANISOTROPY_BINDING 24
#define MATERIAL_TEXTURE_LAST_BINDING 24
#define MATERIAL_TEXTURE_COUNT (MATERIAL_TEXTURE_LAST_BINDING - MATERIAL_TEXTURE_FIRST_BINDING + 1)

#define CAMERA_BINDING 0
#define LIGHT_BINDING 0
#define LIGHT_SHADOWMAP_BINDING 1

#define ENVIROMENT_BINDING 0
#define ENVIROMENT_TEXTURE_FIRST_BINDING 8
#define ENV_TEX_GGX_ENV_BIDING 8
#define ENV_TEX_GGX_LUT_BIDING 9
#define ENV_TEX_LAMBERT_ENV_BIDING 10
#define ENV_TEX_CHARLIE_ENV_BIDING 11
#define ENV_TEX_CHARLIE_LUT_BIDING 12
#define ENV_TEX_SHEEN_ELUT_BIDING 13
#define ENV_TEX_TRANSMISSION_FRAMEBUFFER_BIDING 14
#define ENVIROMENT_TEXTURE_LAST_BINDING 14
#define ENVIROMENT_TEXTURE_COUNT (ENVIROMENT_TEXTURE_LAST_BINDING - ENVIROMENT_TEXTURE_FIRST_BINDING + 1)

#define ALPHAMODE_OPAQUE 0
#define ALPHAMODE_MASK 1
#define ALPHAMODE_BLEND 2

#define LightType_Directional 0
#define LightType_Point 1
#define LightType_Spot 2

//#define HAS_COLOR_0_VEC3
#define HAS_COLOR_0_VEC4
#define HAS_NORMAL_VEC3
#define HAS_TANGENT_VEC4

/****** constants *****/
layout(constant_id = 1) const int USE_IBL = 1;
layout(constant_id = 2) const int USE_PUNCTUAL = 1;
layout(constant_id = 3) const int DEBUG = 0;
layout(constant_id = 5) const int SHADOW_MODE = SHADOW_MODE_PCF;

