void main()
{
    vec4 baseColor = getBaseColor();
    if (u_AlphaMode == ALPHAMODE_OPAQUE) {
        baseColor.a = 1.0;
    }
    
    vec3 color = vec3(0);

    vec3 v = normalize(u_Camera - v_Position);
    NormalInfo normalInfo = getNormalInfo(v);
    
    vec3 n = normalInfo.n;
    vec3 t = normalInfo.t;
    vec3 b = normalInfo.b;
    float NdotV = clampedDot(n, v);
    float TdotV = clampedDot(t, v);
    float BdotV = clampedDot(b, v);

    MaterialInfo materialInfo = initMaterialInfo();
    materialInfo.baseColor = baseColor.rgb;
    // The default index of refraction of 1.5 yields a dielectric normal incidence reflectance of 0.04.
    materialInfo.ior = 1.5;
    materialInfo.f0_dielectric = vec3(0.04);
    materialInfo.specularWeight = 1.0;
    // Anything less than 2% is physically impossible and is instead considered to be shadowing. Compare to "Real-Time-Rendering" 4th editon on page 325.
    materialInfo.f90 = vec3(1.0);
    materialInfo.f90_dielectric = materialInfo.f90;
	
    // If the MR debug output is selected, we have to enforce evaluation of the non-iridescence BRDF functions.
//#if DEBUG == DEBUG_METALLIC_ROUGHNESS
//#undef MATERIAL_IRIDESCENCE
//#endif
#ifdef MATERIAL_IOR
    materialInfo = getIorInfo(materialInfo);
#endif
#ifdef MATERIAL_SPECULARGLOSSINESS
    materialInfo = getSpecularGlossinessInfo(materialInfo);
#endif
	if (MATERIAL_METALLICROUGHNESS)
		materialInfo = getMetallicRoughnessInfo(materialInfo);
    else {
        materialInfo.metallic = u_MetallicFactor;
        materialInfo.perceptualRoughness = u_RoughnessFactor;
    }
    
	if (MATERIAL_SHEEN)
		materialInfo = getSheenInfo(materialInfo);
    else {
        materialInfo.sheenColorFactor = u_SheenColorFactor;
        materialInfo.sheenRoughnessFactor = u_SheenRoughnessFactor;
    }
    
	if (MATERIAL_CLEARCOAT)
		materialInfo = getClearCoatInfo(materialInfo, normalInfo);
    else {
        materialInfo.clearcoatFactor = u_ClearcoatFactor;
        materialInfo.clearcoatRoughness = u_ClearcoatRoughnessFactor;
        materialInfo.clearcoatF0 = vec3(pow((materialInfo.ior - 1.0) / (materialInfo.ior + 1.0), 2.0));
        materialInfo.clearcoatF90 = vec3(1.0);
        materialInfo.clearcoatNormal = getClearcoatNormal(normalInfo);
        materialInfo.clearcoatRoughness = clamp(materialInfo.clearcoatRoughness, 0.0, 1.0);
    }
#ifdef MATERIAL_SPECULAR
	materialInfo = getSpecularInfo(materialInfo);
#endif
	if (MATERIAL_TRANSMISSION)
		materialInfo = getTransmissionInfo(materialInfo);
    else {
        materialInfo.transmissionFactor = 0;
        materialInfo.dispersion = 0;    
    }
	if (MATERIAL_VOLUME)
		materialInfo = getVolumeInfo(materialInfo);
    else {
        materialInfo.thickness = 0;
        materialInfo.attenuationColor = vec3(0);
        materialInfo.attenuationDistance = 0;    
    }
	if (MATERIAL_IRIDESCENCE)
		materialInfo = getIridescenceInfo(materialInfo);
    else {
        materialInfo.iridescenceFactor = u_IridescenceFactor;
        materialInfo.iridescenceThickness = u_IridescenceThicknessMaximum;
        materialInfo.iridescenceIor = u_IridescenceIor;
    }
    
	if (MATERIAL_DIFFUSE_TRANSMISSION)
		materialInfo = getDiffuseTransmissionInfo(materialInfo);
    else {
        materialInfo.diffuseTransmissionFactor = u_DiffuseTransmissionFactor;
        materialInfo.diffuseTransmissionColorFactor = u_DiffuseTransmissionColorFactor;
    }
    
	if (MATERIAL_ANISOTROPY)
		materialInfo = getAnisotropyInfo(materialInfo, normalInfo);
    else {
        materialInfo.anisotropicT = vec3(0, 0, 1);
        materialInfo.anisotropicB = vec3(0, 1, 0);
        materialInfo.anisotropyStrength = 0.0;
    }
    materialInfo.perceptualRoughness = clamp(materialInfo.perceptualRoughness, 0.0, 1.0);
    materialInfo.metallic = clamp(materialInfo.metallic, 0.0, 1.0);
    // Roughness is authored as perceptual roughness; as is convention,
    // convert to material roughness by squaring the perceptual roughness.
    materialInfo.alphaRoughness = materialInfo.perceptualRoughness * materialInfo.perceptualRoughness;

    // LIGHTING
    vec3 iridescenceFresnel_dielectric;
    vec3 iridescenceFresnel_metallic;
	if (MATERIAL_IRIDESCENCE)
	{
		iridescenceFresnel_dielectric = evalIridescence(1.0, materialInfo.iridescenceIor, NdotV, materialInfo.iridescenceThickness, materialInfo.f0_dielectric);
		iridescenceFresnel_metallic = evalIridescence(1.0, materialInfo.iridescenceIor, NdotV, materialInfo.iridescenceThickness, baseColor.rgb);
		if (materialInfo.iridescenceThickness == 0.0) materialInfo.iridescenceFactor = 0.0;
	}

    float diffuseTransmissionThickness = 1.0;
	if (MATERIAL_DIFFUSE_TRANSMISSION && MATERIAL_VOLUME)
		diffuseTransmissionThickness = materialInfo.thickness * 
        (length(vec3(pushConstants.u_ModelMatrix[0].xyz)) + length(vec3(pushConstants.u_ModelMatrix[1].xyz)) + length(vec3(pushConstants.u_ModelMatrix[2].xyz))) / 3.0;
    
    float clearcoatFactor = 0.0;
    vec3 clearcoatFresnel = vec3(0);
	if (MATERIAL_CLEARCOAT)
	{
		clearcoatFactor = materialInfo.clearcoatFactor;
		clearcoatFresnel = F_Schlick(materialInfo.clearcoatF0, materialInfo.clearcoatF90, clampedDot(materialInfo.clearcoatNormal, v));
	}

    // IBL
    vec3 f_diffuse = vec3(0.0);
    vec3 f_specular_transmission = vec3(0.0);
    vec3 f_specular_metal = vec3(0.0);
    vec3 f_specular_dielectric = vec3(0.0);
    vec3 f_metal_brdf_ibl = vec3(0.0);    
    vec3 f_dielectric_brdf_ibl = vec3(0.0);  
    vec3 clearcoat_brdf = vec3(0.0);
    vec3 f_sheen = vec3(0.0);
    float albedoSheenScaling = 1.0;
if (USE_IBL != 0 || MATERIAL_TRANSMISSION)
{
    f_diffuse = getDiffuseLight(n) * baseColor.rgb ;
    if (MATERIAL_DIFFUSE_TRANSMISSION)
	{
        vec3 diffuseTransmissionIBL = getDiffuseLight(-n) * materialInfo.diffuseTransmissionColorFactor;
        if (MATERIAL_VOLUME)
            diffuseTransmissionIBL = applyVolumeAttenuation(diffuseTransmissionIBL, diffuseTransmissionThickness, materialInfo.attenuationColor, materialInfo.attenuationDistance);
        f_diffuse = mix(f_diffuse, diffuseTransmissionIBL, materialInfo.diffuseTransmissionFactor);
    }

    if (MATERIAL_TRANSMISSION)
	{
        f_specular_transmission = getIBLVolumeRefraction(
            n, v,
            materialInfo.perceptualRoughness,
            baseColor.rgb, materialInfo.f0_dielectric, materialInfo.f90,
            v_Position, pushConstants.u_ModelMatrix, u_ViewMatrix, u_ProjectionMatrix,
            materialInfo.ior, materialInfo.thickness, materialInfo.attenuationColor, materialInfo.attenuationDistance, materialInfo.dispersion);
        f_diffuse = mix(f_diffuse, f_specular_transmission, materialInfo.transmissionFactor);
    }

    if (MATERIAL_ANISOTROPY)
	{
        f_specular_metal = getIBLRadianceAnisotropy(n, v, materialInfo.perceptualRoughness, materialInfo.anisotropyStrength, materialInfo.anisotropicB);
        f_specular_dielectric = f_specular_metal;
    }
	else
    {
		f_specular_metal = getIBLRadianceGGX(n, v, materialInfo.perceptualRoughness);
        f_specular_dielectric = f_specular_metal;
    }

    // Calculate fresnel mix for IBL  
    vec3 f_metal_fresnel_ibl = getIBLGGXFresnel(n, v, materialInfo.perceptualRoughness, baseColor.rgb, 1.0);
    f_metal_brdf_ibl = f_metal_fresnel_ibl * f_specular_metal;
    vec3 f_dielectric_fresnel_ibl = getIBLGGXFresnel(n, v, materialInfo.perceptualRoughness, materialInfo.f0_dielectric, materialInfo.specularWeight);
    f_dielectric_brdf_ibl = mix(f_diffuse, f_specular_dielectric,  f_dielectric_fresnel_ibl);
    if (MATERIAL_IRIDESCENCE)
	{
        f_metal_brdf_ibl = mix(f_metal_brdf_ibl, f_specular_metal * iridescenceFresnel_metallic, materialInfo.iridescenceFactor);
        f_dielectric_brdf_ibl = mix(f_dielectric_brdf_ibl, rgb_mix(f_diffuse, f_specular_dielectric, iridescenceFresnel_dielectric), materialInfo.iridescenceFactor);
    }
    color = mix(f_dielectric_brdf_ibl, f_metal_brdf_ibl, materialInfo.metallic);
    
    if (MATERIAL_SHEEN)
	{
        f_sheen = getIBLRadianceCharlie(n, v, materialInfo.sheenRoughnessFactor, materialInfo.sheenColorFactor);
        albedoSheenScaling = 1.0 - max3(materialInfo.sheenColorFactor) * albedoSheenScalingLUT(NdotV, materialInfo.sheenRoughnessFactor);
    }
    color = f_sheen + color * albedoSheenScaling;

    if (MATERIAL_CLEARCOAT)
	{
        clearcoat_brdf = getIBLRadianceGGX(materialInfo.clearcoatNormal, v, materialInfo.clearcoatRoughness);
    }
    color = mix(color, clearcoat_brdf, clearcoatFactor * clearcoatFresnel);

    if (HAS_OCCLUSION_MAP)
	{
        color = color * getOcclusion(); 
	}
}

    // Punctual
if (USE_PUNCTUAL != 0)
{
    for (int i = 0; i < u_LightCount; ++i)
    {
        Light light = u_Lights[i];

        vec3 pointToLight;
        if (light.type != LightType_Directional)
        {
            pointToLight = light.position - v_Position;
        }
        else
        {
            pointToLight = -light.direction;
        }

        vec3 l = normalize(pointToLight);   // Direction from surface point to light
        vec3 h = normalize(l + v);          // Direction of the vector between l and v, called halfway vector
        float shadow = 1.0;
        if (light.type == LightType_Directional) {
            shadow = calculateDirectionalShadow(v_Position, n, l);
        }
        float NdotL = clampedDot(n, l);
        float NdotV = clampedDot(n, v);
        float NdotH = clampedDot(n, h);
        float LdotH = clampedDot(l, h);
        float VdotH = clampedDot(v, h);
        
        // Diffuse
        vec3 lightIntensity = getLighIntensity(light, pointToLight);
        vec3 l_diffuse = lightIntensity * NdotL * BRDF_lambertian(baseColor.rgb);
		if (MATERIAL_DIFFUSE_TRANSMISSION)
		{
			vec3 diffuse_btdf = lightIntensity * clampedDot(-n, l) * BRDF_lambertian(materialInfo.diffuseTransmissionColorFactor);
			if (MATERIAL_VOLUME)
				diffuse_btdf = applyVolumeAttenuation(diffuse_btdf, diffuseTransmissionThickness, materialInfo.attenuationColor, materialInfo.attenuationDistance);
			l_diffuse = mix(l_diffuse, diffuse_btdf, materialInfo.diffuseTransmissionFactor);
		}

        // BTDF (Bidirectional Transmittance Distribution Function)
		if (MATERIAL_TRANSMISSION)
		{
			// If the light ray travels through the geometry, use the point it exits the geometry again.
			// That will change the angle to the light source, if the material refracts the light ray.
			vec3 transmissionRay = getVolumeTransmissionRay(n, v, materialInfo.thickness, materialInfo.ior, pushConstants.u_ModelMatrix);
			pointToLight -= transmissionRay;
			l = normalize(pointToLight);

			vec3 transmittedLight = lightIntensity * getPunctualRadianceTransmission(n, v, l, materialInfo.alphaRoughness, materialInfo.f0_dielectric, materialInfo.f90, baseColor.rgb, materialInfo.ior);
			if (MATERIAL_VOLUME)
				transmittedLight = applyVolumeAttenuation(transmittedLight, length(transmissionRay), materialInfo.attenuationColor, materialInfo.attenuationDistance);
			l_diffuse = mix(l_diffuse, transmittedLight, materialInfo.transmissionFactor);
		}

        // BRDF
        // https://github.com/KhronosGroup/glTF/tree/master/specification/2.0#acknowledgments AppendixB
        vec3 intensity = getLighIntensity(light, pointToLight);    
        vec3 l_specular_metal = vec3(0.0);
        vec3 l_specular_dielectric = vec3(0.0);
		if (MATERIAL_ANISOTROPY)
		{
			l_specular_metal = intensity * NdotL * BRDF_specularGGXAnisotropy(materialInfo.alphaRoughness, materialInfo.anisotropyStrength, n, v, l, h, materialInfo.anisotropicT, materialInfo.anisotropicB);
			l_specular_dielectric = l_specular_metal;
		}
		else
		{
			l_specular_metal = intensity * NdotL * BRDF_specularGGX(materialInfo.alphaRoughness, NdotL, NdotV, NdotH);
			l_specular_dielectric = l_specular_metal;
		}

        vec3 dielectric_fresnel = F_Schlick(materialInfo.f0_dielectric * materialInfo.specularWeight, materialInfo.f90_dielectric, abs(VdotH));
        vec3 metal_fresnel = F_Schlick(baseColor.rgb, vec3(1.0), abs(VdotH));
        vec3 l_metal_brdf = metal_fresnel * l_specular_metal;
        vec3 l_dielectric_brdf = mix(l_diffuse, l_specular_dielectric, dielectric_fresnel); // Do we need to handle vec3 fresnel here?
		if (MATERIAL_IRIDESCENCE)
		{
			l_metal_brdf = mix(l_metal_brdf, l_specular_metal * iridescenceFresnel_metallic, materialInfo.iridescenceFactor);
			l_dielectric_brdf = mix(l_dielectric_brdf, rgb_mix(l_diffuse, l_specular_dielectric, iridescenceFresnel_dielectric), materialInfo.iridescenceFactor);
		}
        vec3 l_color = mix(l_dielectric_brdf, l_metal_brdf, materialInfo.metallic);
        
        vec3 l_sheen = vec3(0.0);
        float l_albedoSheenScaling = 1.0;
		if (MATERIAL_SHEEN)
		{
			l_sheen = intensity * getPunctualRadianceSheen(materialInfo.sheenColorFactor, materialInfo.sheenRoughnessFactor, NdotL, NdotV, NdotH);
			l_albedoSheenScaling = min(1.0 - max3(materialInfo.sheenColorFactor) * albedoSheenScalingLUT(NdotV, materialInfo.sheenRoughnessFactor),
				1.0 - max3(materialInfo.sheenColorFactor) * albedoSheenScalingLUT(NdotL, materialInfo.sheenRoughnessFactor));
		}
        l_color = l_sheen + l_color * l_albedoSheenScaling;
        
        vec3 l_clearcoat_brdf = vec3(0.0);
        if (MATERIAL_CLEARCOAT)
		{
			l_clearcoat_brdf = intensity * getPunctualRadianceClearCoat(materialInfo.clearcoatNormal, v, l, h, VdotH,
				materialInfo.clearcoatF0, materialInfo.clearcoatF90, materialInfo.clearcoatRoughness);
		}
        l_color = mix(l_color, l_clearcoat_brdf, clearcoatFactor * clearcoatFresnel);
        l_color *= shadow;
        
        color += l_color;
    }
}

    // Emissive
    vec3 f_emissive = getEmissive();
#ifdef MATERIAL_UNLIT
    color = baseColor.rgb;
#elif defined(NOT_TRIANGLE) && !defined(HAS_NORMAL_VEC3)
    //Points or Lines with no NORMAL attribute SHOULD be rendered without lighting and instead use the sum of the base color value and the emissive value.
    color = f_emissive + baseColor.rgb;
#else
    color = f_emissive * (1.0 - clearcoatFactor * clearcoatFresnel) + color;
#endif

    if (u_AlphaMode == ALPHAMODE_MASK) {
        // Late discard to avoid sampling artifacts. See https://github.com/KhronosGroup/glTF-Sample-Viewer/issues/267
        if (baseColor.a < u_AlphaCutoff) discard;
        baseColor.a = 1.0;
    }

	if (TONEMAP == TONEMAP_LINEAR) g_finalColor = vec4(color.rgb, baseColor.a);
	else g_finalColor = vec4(toneMap(color * u_Exposure), baseColor.a);
	
    // Debug views:
    if (DEBUG != DEBUG_NONE &&
        DEBUG != DEBUG_SHADOW_MAP_CASCADE_0 &&
        DEBUG != DEBUG_SHADOW_MAP_CASCADE_1 &&
        DEBUG != DEBUG_SHADOW_MAP_CASCADE_2 &&
        DEBUG != DEBUG_SHADOW_MAP_CASCADE_3 &&
        DEBUG != DEBUG_SMAA_SCENE &&
        DEBUG != DEBUG_SMAA_EDGE &&
        DEBUG != DEBUG_SMAA_BLEND &&
        DEBUG != DEBUG_SMAA_FINAL)
    {
        g_finalColor = vec4(1.0);
     
        float frequency = 0.02;
        float gray = 0.9;

        vec2 v1 = step(0.5, fract(frequency * gl_FragCoord.xy));
        vec2 v2 = step(0.5, vec2(1.0) - fract(frequency * gl_FragCoord.xy));
        g_finalColor.rgb *= gray + v1.x * v1.y + v2.x * v2.y;
    }
    
	if (DEBUG == DEBUG_IBL_DIFFUSE) g_finalColor.rgb = f_diffuse;
	if (DEBUG == DEBUG_IBL_SPECULAR_TRANSMISSION) g_finalColor.rgb = f_specular_transmission;
	if (DEBUG == DEBUG_IBL_SPECULAR_METAL) g_finalColor.rgb = f_specular_metal;
	if (DEBUG == DEBUG_IBL_SPECULAR_DIELECTRIC) g_finalColor.rgb = f_specular_dielectric;
	if (DEBUG == DEBUG_IBL_BRDF_METAL) g_finalColor.rgb = f_metal_brdf_ibl;
	if (DEBUG == DEBUG_IBL_BRDF_DIELECTRIC) g_finalColor.rgb = f_dielectric_brdf_ibl;
	if (DEBUG == DEBUG_IBL_BRDF_CLEARCOAT) g_finalColor.rgb = clearcoat_brdf;
	if (DEBUG == DEBUG_IBL_SHEEN) g_finalColor.rgb = f_sheen;
    if (DEBUG == DEBUG_IBL_SHEEN_LIGHT)
    {
        float sheenRoughness = materialInfo.sheenRoughnessFactor;
    
        float NdotV = clampedDot(n, v);
        float lod = sheenRoughness * float(u_MipCount - 1);
        vec3 reflection = normalize(reflect(-v, n));
        vec4 sheenSample = getSheenSample(reflection, lod);
        vec3 sheenLight = sheenSample.rgb;
        g_finalColor.rgb = sheenLight;
    }
    if (DEBUG == DEBUG_IBL_SHEEN_BRDF_POINT || DEBUG == DEBUG_IBL_SHEEN_BRDF)
    {
        float sheenRoughness = materialInfo.sheenRoughnessFactor;
        
        float NdotV = clampedDot(n, v);
        vec2 brdfSamplePoint = clamp(vec2(NdotV, sheenRoughness), vec2(0.0, 0.0), vec2(1.0, 1.0));
        float brdf = texture(u_CharlieLUT, brdfSamplePoint).b;
        if (DEBUG == DEBUG_IBL_SHEEN_BRDF_POINT) g_finalColor.rgb = vec3(brdfSamplePoint, 0.0f);
        else g_finalColor.rgb = vec3(brdf);
    }    
    
	if (DEBUG == DEBUG_VECTOR_V) g_finalColor.rgb = v * 0.5 + vec3(0.5);
	if (DEBUG == DEBUG_VECTOR_L && u_LightCount > 0) 
    {
        Light light = u_Lights[0];
        vec3 pointToLight;
        if (light.type != LightType_Directional) pointToLight = light.position - v_Position;
        else pointToLight = -light.direction;
        vec3 l = normalize(pointToLight);
        g_finalColor.rgb = l * 0.5 + vec3(0.5);
    }
	if (DEBUG == DEBUG_SHADOW_CASCADE) g_finalColor.rgb = getDebugShadowCascadeColor(v_Position);
	if (DEBUG == DEBUG_SHADOW_RESULT) g_finalColor.rgb = getDebugShadowResultColor(v_Position, n);
    
	if (DEBUG == DEBUG_DIFFUSE) g_finalColor.rgb = f_diffuse;
	if (DEBUG == DEBUG_UV_0) g_finalColor.rgb = vec3(v_texcoord_0, 0);
	//if (DEBUG == DEBUG_UV_1) g_finalColor.rgb = vec3(v_texcoord_1, 0);
	if (DEBUG == DEBUG_UV_1)
	{
        vec2 UV = getNormalUV();
        vec2 uv_dx = dFdx(UV);
        vec2 uv_dy = -dFdy(UV);
        
        if (length(uv_dx) <= 1e-2) uv_dx = vec2(1.0, 0.0);
        if (length(uv_dy) <= 1e-2) uv_dy = vec2(0.0, 1.0);
        vec3 t_ = (uv_dy.t * dFdx(v_Position) - uv_dx.t * -dFdy(v_Position)) / (uv_dx.s * uv_dy.t - uv_dy.s * uv_dx.t);
    
        vec3 n, t, b, ng;
        // Compute geometrical TBN:
    #ifdef HAS_NORMAL_VEC3
    #ifdef HAS_TANGENT_VEC4
        // Trivial TBN computation, present as vertex attribute.
        // Normalize eigenvectors as matrix is linearly interpolated.
        t = normalize(v_TBN[0]);
        b = normalize(v_TBN[1]);
        ng = normalize(v_TBN[2]);
    #else
        // Normals are either present as vertex attributes or approximated.
        ng = normalize(v_Normal);
        t = normalize(t_ - ng * dot(ng, t_));
        b = cross(ng, t);
    #endif
    #else
        ng = normalize(cross(dFdx(v_Position), dFdy(v_Position)));
        t = normalize(t_ - ng * dot(ng, t_));
        b = cross(ng, t);
    #endif    
    
		g_finalColor.rgb = t * 0.5 + vec3(0.5); //vec3(normalize(uv_dy), 0);
	}
	if (HAS_NORMAL_MAP && DEBUG == DEBUG_NORMAL_TEXTURE) g_finalColor.rgb = (normalInfo.ntex + 1.0) / 2.0;
	if (DEBUG == DEBUG_SHADING_NORMAL) g_finalColor.rgb = (n + 1.0) / 2.0;
	if (DEBUG == DEBUG_GEOMETRY_NORMAL) g_finalColor.rgb = (normalInfo.ng + 1.0) / 2.0;
	if (DEBUG == DEBUG_GEOMETRY_TANGENT) g_finalColor.rgb = (normalInfo.t + 1.0) / 2.0;
	if (DEBUG == DEBUG_GEOMETRY_BITANGENT) g_finalColor.rgb = (normalInfo.b + 1.0) / 2.0;

	if (DEBUG == DEBUG_ALPHA) g_finalColor.rgb = vec3(baseColor.a);
	if (HAS_OCCLUSION_MAP && DEBUG == DEBUG_OCCLUSION) g_finalColor.rgb = vec3(texture(u_OcclusionSampler,  getOcclusionUV()).r);
	if (DEBUG == DEBUG_EMISSIVE) g_finalColor.rgb = linearTosRGB(f_emissive);
    // MR:
#ifdef MATERIAL_METALLICROUGHNESS
	if (DEBUG == DEBUG_METALLIC) g_finalColor.rgb = vec3(materialInfo.metallic);
	if (DEBUG == DEBUG_ROUGHNESS) g_finalColor.rgb = vec3(materialInfo.perceptualRoughness);
	if (DEBUG == DEBUG_BASE_COLOR) g_finalColor.rgb = linearTosRGB(materialInfo.baseColor);
#endif
    // Clearcoat:
#ifdef MATERIAL_CLEARCOAT
	if (DEBUG == DEBUG_CLEARCOAT_FACTOR) g_finalColor.rgb = vec3(materialInfo.clearcoatFactor);
	if (DEBUG == DEBUG_CLEARCOAT_ROUGHNESS) g_finalColor.rgb = vec3(materialInfo.clearcoatRoughness);
	if (DEBUG == DEBUG_CLEARCOAT_NORMAL) g_finalColor.rgb = (materialInfo.clearcoatNormal + vec3(1)) / 2.0;
#endif
    // Sheen:
#ifdef MATERIAL_SHEEN
	if (DEBUG == DEBUG_SHEEN_COLOR) g_finalColor.rgb = materialInfo.sheenColorFactor;
	if (DEBUG == DEBUG_SHEEN_ROUGHNESS) g_finalColor.rgb = vec3(materialInfo.sheenRoughnessFactor);
#endif
    // Transmission:
#ifdef MATERIAL_TRANSMISSION
	if (DEBUG == DEBUG_TRANSMISSION_FACTOR) g_finalColor.rgb = vec3(materialInfo.transmissionFactor);
#endif
	// Volume:
#ifdef MATERIAL_VOLUME
	if (DEBUG == DEBUG_VOLUME_THICKNESS) g_finalColor.rgb = vec3(materialInfo.thickness / u_ThicknessFactor);
#endif
    // Iridescence:
#ifdef MATERIAL_IRIDESCENCE
	if (DEBUG == DEBUG_IRIDESCENCE_FACTOR) g_finalColor.rgb = vec3(materialInfo.iridescenceFactor);
	if (DEBUG == DEBUG_IRIDESCENCE_THICKNESS) g_finalColor.rgb = vec3(materialInfo.iridescenceThickness / 1200.0);
#endif
    // Anisotropy:
#ifdef MATERIAL_ANISOTROPY
	if (DEBUG == DEBUG_ANISOTROPIC_STRENGTH) g_finalColor.rgb = vec3(materialInfo.anisotropyStrength);
	if (HAS_ANISOTROPY_MAP && DEBUG == DEBUG_ANISOTROPIC_DIRECTION)
	{
		vec2 direction = vec2(1.0, 0.0);
		direction = texture(u_AnisotropySampler, getAnisotropyUV()).xy;
		direction = direction * 2.0 - vec2(1.0); // [0, 1] -> [-1, 1]

		vec2 directionRotation = u_Anisotropy.xy; // cos(theta), sin(theta)
		mat2 rotationMatrix = mat2(directionRotation.x, directionRotation.y, -directionRotation.y, directionRotation.x);
		direction = (direction + vec2(1.0)) * 0.5; // [-1, 1] -> [0, 1]

		g_finalColor.rgb = vec3(direction, 0.0);
	}
#endif
    // Diffuse Transmission:
#ifdef MATERIAL_DIFFUSE_TRANSMISSION
	if (DEBUG == DEBUG_DIFFUSE_TRANSMISSION_FACTOR) g_finalColor.rgb = linearTosRGB(vec3(materialInfo.diffuseTransmissionFactor));
	if (DEBUG == DEBUG_DIFFUSE_TRANSMISSION_COLOR_FACTOR) g_finalColor.rgb = linearTosRGB(materialInfo.diffuseTransmissionColorFactor);
#endif
}
