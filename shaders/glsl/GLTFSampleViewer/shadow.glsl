vec3 projectToShadowSpace(vec3 worldPos)
{
	vec4 shadowClip = u_ShadowViewProjection * vec4(worldPos, 1.0);
	if (shadowClip.w <= 0.0) return vec3(-1.0);

	vec3 shadowNdc = shadowClip.xyz / shadowClip.w;
	return vec3(shadowNdc.xy * 0.5 + 0.5, shadowNdc.z);
}

float calculateDirectionalShadow(vec3 worldPos, vec3 normal, vec3 lightDir)
{
	if (u_ShadowEnabled == 0) return 1.0;

	vec3 projCoord = projectToShadowSpace(worldPos);
	if (projCoord.x < 0.0 || projCoord.x > 1.0 || projCoord.y < 0.0 || projCoord.y > 1.0) return 1.0;
	if (projCoord.z < 0.0 || projCoord.z > 1.0) return 1.0;

	float ndotl = clampedDot(normalize(normal), normalize(lightDir));
	float slopeBias = u_ShadowBias * (1.0 - ndotl);
	float bias = max(u_ShadowBias, slopeBias);
	float depth = texture(u_ShadowSampler, projCoord.xy).r;
	return (projCoord.z - bias <= depth) ? 1.0 : 0.0;
}
