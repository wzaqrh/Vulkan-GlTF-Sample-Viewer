vec3 projectToShadowSpace(vec3 worldPos)
{
	vec4 shadowClip = u_ShadowViewProjection * vec4(worldPos, 1.0);
	if (shadowClip.w <= 0.0) return vec3(-1.0);

	vec3 shadowNdc = shadowClip.xyz / shadowClip.w;
	return vec3(shadowNdc.xy * 0.5 + 0.5, shadowNdc.z);
}

float computeShadowBias(vec3 normal, vec3 lightDir, vec3 projCoord)
{
	float ndotl = clampedDot(normalize(normal), normalize(lightDir));
	float normalBias = u_ShadowNormalBias * (1.0 - ndotl);
	float rpdb = u_ShadowRpdb * max(abs(dFdx(projCoord.z)), abs(dFdy(projCoord.z)));
	return max(u_ShadowBias, u_ShadowBias + normalBias + rpdb);
}

float sampleShadowCmp(vec2 uv, float compareDepth)
{
	float depth = texture(u_ShadowSampler, uv).r;
	return (compareDepth <= depth) ? 1.0 : 0.0;
}

float calculateShadowPCF(vec3 projCoord, float bias)
{
	vec2 texelSize = 1.0 / vec2(textureSize(u_ShadowSampler, 0));
	int radius = int(max(0.0, floor(u_ShadowPcfRadius + 0.5)));
	if (radius == 0) return sampleShadowCmp(projCoord.xy, projCoord.z - bias);

	float shadow = 0.0;
	int taps = 0;
	for (int y = -radius; y <= radius; ++y) {
		for (int x = -radius; x <= radius; ++x) {
			vec2 uv = projCoord.xy + vec2(x, y) * texelSize;
			shadow += sampleShadowCmp(uv, projCoord.z - bias);
			taps++;
		}
	}
	return shadow / float(max(taps, 1));
}

float calculateShadowVSMPlaceholder(vec3 projCoord, float bias)
{
	// 先保留 VSM 分支骨架；后续接入 moments + blur 后替换为真实 VSM 求值。
	return sampleShadowCmp(projCoord.xy, projCoord.z - bias);
}

float calculateDirectionalShadow(vec3 worldPos, vec3 normal, vec3 lightDir)
{
	if (u_ShadowEnabled == 0 || SHADOW_MODE == SHADOW_MODE_NONE) return 1.0;

	vec3 projCoord = projectToShadowSpace(worldPos);
	if (projCoord.x < 0.0 || projCoord.x > 1.0 || projCoord.y < 0.0 || projCoord.y > 1.0) return 1.0;
	if (projCoord.z < 0.0 || projCoord.z > 1.0) return 1.0;

	float bias = computeShadowBias(normal, lightDir, projCoord);
	if (SHADOW_MODE == SHADOW_MODE_PCF) return calculateShadowPCF(projCoord, bias);
	if (SHADOW_MODE == SHADOW_MODE_VSM) return calculateShadowVSMPlaceholder(projCoord, bias);
	return 1.0;
}
