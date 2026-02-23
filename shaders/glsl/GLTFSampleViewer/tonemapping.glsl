#ifndef TONEMAP_KHR_PBR_NEUTRAL
#define TONEMAP_KHR_PBR_NEUTRAL 0
#endif
#ifndef TONEMAP_ACES_HILL_EXPOSURE_BOOST
#define TONEMAP_ACES_HILL_EXPOSURE_BOOST 1
#endif
#ifndef TONEMAP_ACES_NARKOWICZ
#define TONEMAP_ACES_NARKOWICZ 2
#endif
#ifndef TONEMAP_ACES_HILL
#define TONEMAP_ACES_HILL 3
#endif
#ifndef TONEMAP_LINEAR
#define TONEMAP_LINEAR 4
#endif

const float GAMMA = 2.2;
const float INV_GAMMA = 1.0 / GAMMA;
const mat3 ACESInputMat = mat3
(
    0.59719, 0.07600, 0.02840,
    0.35458, 0.90834, 0.13383,
    0.04823, 0.01566, 0.83777
);
const mat3 ACESOutputMat = mat3
(
    1.60475, -0.10208, -0.00327,
    -0.53108,  1.10813, -0.07276,
    -0.07367, -0.00605,  1.07602
);

vec3 linearTosRGB(vec3 color)
{
    return pow(color, vec3(INV_GAMMA));
}

vec3 toneMapACES_Narkowicz(vec3 color)
{
    const float A = 2.51;
    const float B = 0.03;
    const float C = 2.43;
    const float D = 0.59;
    const float E = 0.14;
    return clamp((color * (A * color + B)) / (color * (C * color + D) + E), 0.0, 1.0);
}

vec3 RRTAndODTFit(vec3 color)
{
    vec3 a = color * (color + 0.0245786) - 0.000090537;
    vec3 b = color * (0.983729 * color + 0.4329510) + 0.238081;
    return a / b;
}

vec3 toneMapACES_Hill(vec3 color)
{
    color = ACESInputMat * color;
    color = RRTAndODTFit(color);
    color = ACESOutputMat * color;
    return clamp(color, 0.0, 1.0);
}

vec3 toneMap_KhronosPbrNeutral(vec3 color)
{
    const float startCompression = 0.8 - 0.04;
    const float desaturation = 0.15;

    float x = min(color.r, min(color.g, color.b));
    float offset = x < 0.08 ? x - 6.25 * x * x : 0.04;
    color -= offset;

    float peak = max(color.r, max(color.g, color.b));
    if (peak < startCompression) return color;

    const float d = 1.0 - startCompression;
    float newPeak = 1.0 - d * d / (peak + d - startCompression);
    color *= newPeak / peak;

    float g = 1.0 - 1.0 / (desaturation * (peak - newPeak) + 1.0);
    return mix(color, newPeak * vec3(1.0), g);
}

vec3 toneMapByMode(vec3 color, int toneMapMode)
{
	if (toneMapMode == TONEMAP_ACES_NARKOWICZ)
	{
		color = toneMapACES_Narkowicz(color);
	}
	else if (toneMapMode == TONEMAP_ACES_HILL)
	{
		color = toneMapACES_Hill(color);
	}
	else if (toneMapMode == TONEMAP_ACES_HILL_EXPOSURE_BOOST)
	{
		color /= 0.6;
		color = toneMapACES_Hill(color);
	}
	else if (toneMapMode == TONEMAP_KHR_PBR_NEUTRAL)
	{
		color = toneMap_KhronosPbrNeutral(color);
	}
	return linearTosRGB(color);
}

vec3 toneMapWithExposure(vec3 color, float exposure, int toneMapMode)
{
    if (toneMapMode == TONEMAP_LINEAR) return color;
    return toneMapByMode(color * exposure, toneMapMode);
}

