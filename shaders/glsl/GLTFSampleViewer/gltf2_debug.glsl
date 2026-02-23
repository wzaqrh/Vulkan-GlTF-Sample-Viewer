vec3 getDebugShadowCascadeColor(vec3 worldPos)
{
    float v = getShadowCascadeDebugValue(worldPos);
    return vec3(v);
}
