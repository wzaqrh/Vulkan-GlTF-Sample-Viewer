#version 450

layout(set = 0, binding = 0) uniform sampler2D u_Panorama;

layout(location = 0) in vec2 inUV;

layout(location = 0) out vec4 outFace0;
layout(location = 1) out vec4 outFace1;
layout(location = 2) out vec4 outFace2;
layout(location = 3) out vec4 outFace3;
layout(location = 4) out vec4 outFace4;
layout(location = 5) out vec4 outFace5;

const float kPi = 3.1415926535897932384626433832795;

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

vec2 dirToPanoramaUv(vec3 dir)
{
	return vec2(
		0.5 + 0.5 * atan(dir.z, dir.x) / kPi,
		1.0 - acos(clamp(dir.y, -1.0, 1.0)) / kPi);
}

vec4 sampleFace(int face)
{
	vec3 dir = uvToFaceDir(face, inUV);
	vec2 panoUv = dirToPanoramaUv(dir);
	return vec4(texture(u_Panorama, panoUv).rgb, 1.0);
}

void main()
{
	outFace0 = sampleFace(0);
	outFace1 = sampleFace(1);
	outFace2 = sampleFace(2);
	outFace3 = sampleFace(3);
	outFace4 = sampleFace(4);
	outFace5 = sampleFace(5);
}

