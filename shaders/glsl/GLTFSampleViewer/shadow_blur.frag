#version 450

layout(constant_id = 0) const int BLUR_AXIS = 0;

layout(location = 0) in vec2 inUV;
layout(location = 0) out vec2 outMoments;

layout(set = 0, binding = 0) uniform sampler2D u_InputMoments;

layout(push_constant) uniform BlurPush
{
	vec2 texelSize;
	ivec2 misc;
} u_BlurPush;

void main()
{
	const float w[5] = float[](
		0.2270270270,
		0.1945945946,
		0.1216216216,
		0.0540540541,
		0.0162162162
	);

	int radius = clamp(u_BlurPush.misc.x, 0, 4);
	vec2 axis = (BLUR_AXIS == 0) ? vec2(u_BlurPush.texelSize.x, 0.0) : vec2(0.0, u_BlurPush.texelSize.y);

	vec2 acc = texture(u_InputMoments, inUV).rg * w[0];
	float sumW = w[0];
	for (int i = 1; i <= 4; ++i) {
		if (i > radius) break;
		vec2 o = axis * float(i);
		vec2 p = texture(u_InputMoments, inUV + o).rg;
		vec2 n = texture(u_InputMoments, inUV - o).rg;
		acc += (p + n) * w[i];
		sumW += 2.0 * w[i];
	}

	outMoments = acc / max(sumW, 1e-6);
}
