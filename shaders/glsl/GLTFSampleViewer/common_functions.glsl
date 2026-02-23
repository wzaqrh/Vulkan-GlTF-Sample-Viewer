#include "tonemapping.glsl"

vec3 sRGBToLinear(vec3 srgbIn)
{
	return vec3(pow(srgbIn.xyz, vec3(GAMMA)));
}
vec4 sRGBToLinear(vec4 srgbIn)
{
	return vec4(sRGBToLinear(srgbIn.xyz), srgbIn.w);
}
vec3 toneMap(vec3 color)
{
	return toneMapByMode(color, TONEMAP);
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
