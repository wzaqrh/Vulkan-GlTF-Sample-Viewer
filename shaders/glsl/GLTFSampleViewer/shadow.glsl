float getCascadeSplit(int cascadeIndex)
{
    if (cascadeIndex == 0) return u_ShadowCascadeSplits.x;
    if (cascadeIndex == 1) return u_ShadowCascadeSplits.y;
    if (cascadeIndex == 2) return u_ShadowCascadeSplits.z;
    return u_ShadowCascadeSplits.w;
}

int selectShadowCascade(vec3 worldPos)
{
    int cascadeCount = clamp(u_ShadowCascadeCount, 1, SHADOW_CASCADE_MAX);
    float viewDepth = -(u_ViewMatrix * vec4(worldPos, 1.0)).z;
    int cascadeIndex = cascadeCount - 1;
    for (int i = 0; i < SHADOW_CASCADE_MAX; ++i)
    {
        if (i >= cascadeCount) break;
        if (viewDepth <= getCascadeSplit(i))
        {
            cascadeIndex = i;
            break;
        }
    }
    return cascadeIndex;
}

float getCascadeBlendFactor(int cascadeIndex)
{
    int cascadeCount = clamp(u_ShadowCascadeCount, 1, SHADOW_CASCADE_MAX);
    if (cascadeCount <= 1) return 0.0;
    return clamp(float(cascadeIndex) / float(cascadeCount - 1), 0.0, 1.0);
}

vec3 projectToShadowSpace(vec3 worldPos, int cascadeIndex)
{
    vec4 shadowClip = u_ShadowViewProjection[cascadeIndex] * vec4(worldPos, 1.0);
    if (shadowClip.w <= 0.0) return vec3(-2.0);

    vec3 shadowNdc = shadowClip.xyz / shadowClip.w;
    return vec3(shadowNdc.xy * 0.5 + 0.5, shadowNdc.z);
}

float computeShadowBias(vec3 normal, vec3 lightDir, vec3 worldPos, int cascadeIndex)
{
    float cascadeFactor = getCascadeBlendFactor(cascadeIndex);
    float normalBiasScale = mix(u_ShadowCascadeBiasScale.x, u_ShadowCascadeBiasScale.y, cascadeFactor);
    float rpdbScale = mix(u_ShadowCascadeBiasScale.z, u_ShadowCascadeBiasScale.w, cascadeFactor);
    float ndotl = clampedDot(normalize(normal), normalize(lightDir));
    float normalBias = u_ShadowNormalBias * max(normalBiasScale, 0.0) * (1.0 - ndotl);

    float viewDepth = -(u_ViewMatrix * vec4(worldPos, 1.0)).z;
    float viewDepthGrad = max(abs(dFdx(viewDepth)), abs(dFdy(viewDepth)));
    float splitStart = (cascadeIndex == 0) ? 0.0 : getCascadeSplit(cascadeIndex - 1);
    float splitEnd = getCascadeSplit(cascadeIndex);
    float splitSpan = max(0.01, splitEnd - splitStart);
    float rpdbGrad = clamp(viewDepthGrad / splitSpan, 0.0, 0.25);
    float splitBand = max(splitSpan * max(0.02, clamp(u_ShadowCascadeBlend, 0.0, 0.5)), 0.10);
    float distToSplit = min(abs(viewDepth - splitStart), abs(viewDepth - splitEnd));
    float splitFade = smoothstep(0.0, splitBand, distToSplit);

    float rpdb = u_ShadowRpdb * max(rpdbScale, 0.0) * rpdbGrad * splitFade;
    return max(u_ShadowBias, u_ShadowBias + normalBias + rpdb);
}

float sampleShadowCmp(vec2 uv, float compareDepth, int cascadeIndex)
{
    vec2 texelSize = 1.0 / vec2(textureSize(u_ShadowSampler, 0).xy);
    vec2 uvClamped = clamp(uv, texelSize * 0.5, vec2(1.0) - texelSize * 0.5);
    float depth = texture(u_ShadowSampler, vec3(uvClamped, float(cascadeIndex))).r;
    return (compareDepth <= depth) ? 1.0 : 0.0;
}

int getShadowPcfRadius()
{
    int quality = clamp(u_ShadowPcfQuality, SHADOW_PCF_QUALITY_LOW, SHADOW_PCF_QUALITY_HIGH);
    int userRadius = int(max(0.0, floor(u_ShadowPcfRadius + 0.5)));
    int qualityLimit = 1;
    if (quality == SHADOW_PCF_QUALITY_MEDIUM) qualityLimit = 2;
    if (quality == SHADOW_PCF_QUALITY_HIGH) qualityLimit = 3;
    return min(userRadius, qualityLimit);
}

float calculateShadowPCF(vec3 projCoord, float bias, int cascadeIndex)
{
    vec2 texelSize = 1.0 / vec2(textureSize(u_ShadowSampler, 0).xy);
    int radius = getShadowPcfRadius();
    if (radius == 0) return sampleShadowCmp(projCoord.xy, projCoord.z - bias, cascadeIndex);

    float shadow = 0.0;
    int taps = 0;
    for (int y = -3; y <= 3; ++y)
    {
        for (int x = -3; x <= 3; ++x)
        {
            if (abs(x) > radius || abs(y) > radius) continue;
            vec2 uv = projCoord.xy + vec2(x, y) * texelSize;
            shadow += sampleShadowCmp(uv, projCoord.z - bias, cascadeIndex);
            taps++;
        }
    }
    return shadow / float(max(taps, 1));
}

float reduceLightBleed(float pMax, float amount)
{
    amount = clamp(amount, 0.0, 1.0);
    return clamp((pMax - amount) / max(1e-5, 1.0 - amount), 0.0, 1.0);
}

float calculateShadowVSM(vec3 projCoord, float bias, int cascadeIndex)
{
    vec2 texelSize = 1.0 / vec2(textureSize(u_ShadowSampler, 0).xy);
    vec2 uvClamped = clamp(projCoord.xy, texelSize * 0.5, vec2(1.0) - texelSize * 0.5);
    vec2 moments = texture(u_ShadowSampler, vec3(uvClamped, float(cascadeIndex))).rg;
    float compareDepth = clamp(projCoord.z - bias, 0.0, 1.0);

    float lit = (compareDepth <= moments.x) ? 1.0 : 0.0;
    float variance = max(moments.y - moments.x * moments.x, u_ShadowVsmMinVariance);
    float depthDelta = compareDepth - moments.x;
    float pMax = variance / (variance + depthDelta * depthDelta);
    pMax = reduceLightBleed(pMax, u_ShadowVsmLightBleedReduction);
    return max(lit, pMax);
}

float calculateShadowSimple(vec3 projCoord, float bias, int cascadeIndex)
{
    return sampleShadowCmp(projCoord.xy, projCoord.z - bias, cascadeIndex);
}

float evaluateCascadeShadow(vec3 worldPos, vec3 normal, vec3 lightDir, int cascadeIndex, out bool valid)
{
    vec3 projCoord = projectToShadowSpace(worldPos, cascadeIndex);
    if (projCoord.z <= -1.5) {
        valid = false;
        return 1.0;
    }
    valid = true;
    vec3 projCoordClamped = vec3(clamp(projCoord.xy, vec2(0.0), vec2(1.0)), clamp(projCoord.z, 0.0, 1.0));
    float bias = computeShadowBias(normal, lightDir, worldPos, cascadeIndex);
    if (SHADOW_MODE == SHADOW_MODE_SIMPLE) return calculateShadowSimple(projCoordClamped, bias, cascadeIndex);
    if (SHADOW_MODE == SHADOW_MODE_PCF) return calculateShadowPCF(projCoordClamped, bias, cascadeIndex);
    if (SHADOW_MODE == SHADOW_MODE_VSM) return calculateShadowVSM(projCoordClamped, bias, cascadeIndex);
    return 1.0;
}

float getCascadeStitchBand(int cascadeIndex)
{
    float startDepth = (cascadeIndex == 0) ? 0.0 : getCascadeSplit(cascadeIndex - 1);
    float endDepth = getCascadeSplit(cascadeIndex);
    float span = max(0.01, endDepth - startDepth);
    float ratioBand = span * clamp(u_ShadowCascadeBlend, 0.0, 0.5);
    return max(max(span * 0.02, ratioBand), 0.05);
}

float calculateDirectionalShadow(vec3 worldPos, vec3 normal, vec3 lightDir)
{
    if (u_ShadowEnabled == 0 || SHADOW_MODE == SHADOW_MODE_NONE) return 1.0;

    int cascadeCount = clamp(u_ShadowCascadeCount, 1, SHADOW_CASCADE_MAX);
    float viewDepth = -(u_ViewMatrix * vec4(worldPos, 1.0)).z;
    int cascadeIndexBase = selectShadowCascade(worldPos);
    float shadowValue = 1.0;
    bool hasShadow = false;

    for (int cascadeIndex = cascadeIndexBase; cascadeIndex < cascadeCount; ++cascadeIndex)
    {
        bool valid = false;
        float value = evaluateCascadeShadow(worldPos, normal, lightDir, cascadeIndex, valid);
        if (valid) {
            shadowValue = value;
            hasShadow = true;
            cascadeIndexBase = cascadeIndex;
        }
        else {
            break;
        }
    }
    if (!hasShadow) return 1.0;

    float stitchBand = getCascadeStitchBand(cascadeIndexBase);
    float blendedShadow = shadowValue;
    if (cascadeIndexBase > 0) {
        float splitPrev = getCascadeSplit(cascadeIndexBase - 1);
        if (abs(viewDepth - splitPrev) <= stitchBand) {
            bool validPrev = false;
            float valuePrev = evaluateCascadeShadow(worldPos, normal, lightDir, cascadeIndexBase - 1, validPrev);
            if (validPrev) blendedShadow = min(blendedShadow, valuePrev);
        }
    }
    if (cascadeIndexBase < cascadeCount - 1) {
        float splitCurr = getCascadeSplit(cascadeIndexBase);
        if (abs(viewDepth - splitCurr) <= stitchBand) {
            bool validNext = false;
            float valueNext = evaluateCascadeShadow(worldPos, normal, lightDir, cascadeIndexBase + 1, validNext);
            if (validNext) blendedShadow = min(blendedShadow, valueNext);
        }
    }

    return blendedShadow;
}

float getShadowCascadeDebugValue(vec3 worldPos)
{
    int cascadeIndex = selectShadowCascade(worldPos);
    int cascadeCount = clamp(u_ShadowCascadeCount, 1, SHADOW_CASCADE_MAX);
    return float(cascadeIndex + 1) / float(cascadeCount);
}

float getDirectionalShadowDebugValue(vec3 worldPos, vec3 normal)
{
    if (u_ShadowEnabled == 0 || SHADOW_MODE == SHADOW_MODE_NONE) return 1.0;

    int lightCount = clamp(u_LightCount, 0, LIGHT_COUNT);
    for (int i = 0; i < LIGHT_COUNT; ++i)
    {
        if (i >= lightCount) break;
        if (u_Lights[i].type != LightType_Directional) continue;

        vec3 lightDirection = -u_Lights[i].direction;
        if (dot(lightDirection, lightDirection) <= 1e-8) continue;

        vec3 l = normalize(lightDirection);
        return calculateDirectionalShadow(worldPos, normal, l);
    }

    return 1.0;
}

float getShadowMapDebugValue(vec3 worldPos, int cascadeIndex)
{
    int cascadeCount = clamp(u_ShadowCascadeCount, 1, SHADOW_CASCADE_MAX);
    if (u_ShadowEnabled == 0) return 0.0;
    if (cascadeIndex < 0 || cascadeIndex >= cascadeCount) return 0.0;

    vec3 projCoord = projectToShadowSpace(worldPos, cascadeIndex);
    if (projCoord.x < 0.0 || projCoord.x > 1.0 || projCoord.y < 0.0 || projCoord.y > 1.0) return 0.0;
    if (projCoord.z < 0.0 || projCoord.z > 1.0) return 0.0;

    return texture(u_ShadowSampler, vec3(projCoord.xy, float(cascadeIndex))).r;
}
