#version 450

layout(set = 0, binding = 0) uniform samplerCube u_InputCube;

layout(push_constant) uniform FilterPush
{
	float roughness;
	uint sampleCount;
	uint mipLevel;
	uint cubeWidth;
	float lodBias;
	uint distribution;
} u_FilterPush;

layout(location = 0) in vec2 inUV;

layout(location = 0) out vec4 outFace0;
layout(location = 1) out vec4 outFace1;
layout(location = 2) out vec4 outFace2;
layout(location = 3) out vec4 outFace3;
layout(location = 4) out vec4 outFace4;
layout(location = 5) out vec4 outFace5;
layout(location = 6) out vec3 outLut;

vec3 uvToFaceDir(int face, vec2 uv01)
{
	vec2 uv = uv01 * 2.0 - 1.0;
	if (face == 0) return normalize(vec3(1.0, uv.y, -uv.x));
	if (face == 1) return normalize(vec3(-1.0, uv.y, uv.x));
	if (face == 2) return normalize(vec3(uv.x, -1.0, uv.y));
	if (face == 3) return normalize(vec3(uv.x, 1.0, -uv.y));
	if (face == 4) return normalize(vec3(uv.x, uv.y, 1.0));
	return normalize(vec3(-uv.x, uv.y, -1.0));
}

vec3 filterFaceColor(int face)
{
	vec3 dir = uvToFaceDir(face, inUV);
	float lod = max(0.0, u_FilterPush.roughness * float(u_FilterPush.mipLevel) + u_FilterPush.lodBias);
	return textureLod(u_InputCube, dir, lod).rgb;
}

void main()
{
	outFace0 = vec4(filterFaceColor(0), 1.0);
	outFace1 = vec4(filterFaceColor(1), 1.0);
	outFace2 = vec4(filterFaceColor(2), 1.0);
	outFace3 = vec4(filterFaceColor(3), 1.0);
	outFace4 = vec4(filterFaceColor(4), 1.0);
	outFace5 = vec4(filterFaceColor(5), 1.0);
	outLut = vec3(clamp(inUV, vec2(0.0), vec2(1.0)), u_FilterPush.roughness);
}

