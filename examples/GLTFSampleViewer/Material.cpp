#include "Material.h"
#include "ResourceUuid.h"

namespace
{
std::string toLowerAscii(std::string value)
{
	for (char& ch : value) {
		if (ch >= 'A' && ch <= 'Z') ch = char(ch - 'A' + 'a');
	}
	return value;
}
}

void MaterialProperties::reset()
{
	id = createResourceUuid();
	textureIndexs.fill(-1);
	doubleSided = false;
	params = {};

	mat3 mat3_identity(1.0f);
	for (int i = 0; i < MATERIAL_TEXTURE_COUNT; ++i) {
		params.getSamplerUVTransform(i) = mat3_identity;
		params.getSamplerUVSet(i) = -2;
		params.getSamplerTexIndex(i) = 0;
	}

	params.u_BaseColorFactor = vec4(1, 1, 1, 1);
	params.u_NormalScale = 1;
	params.u_MetallicFactor = 1;
	params.u_RoughnessFactor = 1;
	params.u_SheenRoughnessFactor = 0;
	params.u_SheenColorFactor = vec3(0, 0, 0);
	params.u_SpecularColorFactor = vec3(1, 1, 1);
	params.u_SpecularFactor = 1;
	params.u_ClearcoatNormalScale = 1;
	params.u_ClearcoatFactor = 0;
	params.u_ClearcoatRoughnessFactor = 0;
	params.u_TransmissionFactor = 0;
	params.u_AttenuationColor = vec3(1, 1, 1);
	params.u_EmissiveFactor = vec3(0, 0, 0);
	params.u_ThicknessFactor = 0;
	params.u_AttenuationDistance = FLT_MAX;
	params.u_OcclusionStrength = 1;
	params.u_Ior = 1.5;
	params.u_AlphaCutoff = 0.5;
	params.u_IridescenceFactor = 0;
	params.u_IridescenceIor = 1.3;
	params.u_IridescenceThicknessMinimum = 100.0;
	params.u_IridescenceThicknessMaximum = 400.0;
	params.u_DiffuseTransmissionFactor = 0;
	params.u_DiffuseTransmissionColorFactor = vec3(1, 1, 1);
	params.u_Anisotropy = vec3(1, 0, 0);
	params.u_Dispersion = 0;
	params.u_EmissiveStrength = 1;
	params.u_AlphaMode = 0;
}

MaterialProperties MaterialProperties::createDefault()
{
	MaterialProperties props;
	props.reset();
	return props;
}

MaterialProperties MaterialProperties::createPreset(const std::string& presetName)
{
	MaterialProperties props = createDefault();
	const std::string key = toLowerAscii(presetName);

	if (key == "matte") {
		props.params.u_MetallicFactor = 0.0f;
		props.params.u_RoughnessFactor = 1.0f;
		return props;
	}
	if (key == "metal") {
		props.params.u_MetallicFactor = 1.0f;
		props.params.u_RoughnessFactor = 0.2f;
		return props;
	}
	if (key == "fabric") {
		props.params.u_MetallicFactor = 0.0f;
		props.params.u_RoughnessFactor = 0.9f;
		props.params.u_SheenColorFactor = vec3(0.25f, 0.25f, 0.25f);
		props.params.u_SheenRoughnessFactor = 0.8f;
		return props;
	}
	if (key == "velvet") {
		props.params.u_MetallicFactor = 0.0f;
		props.params.u_RoughnessFactor = 1.0f;
		props.params.u_SheenColorFactor = vec3(0.6f, 0.1f, 0.1f);
		props.params.u_SheenRoughnessFactor = 0.95f;
		return props;
	}
	return props;
}

void Material::createHardware(vks::VulkanDevice* vulkanDevice, VkDescriptorPool descriptorPool, VkDescriptorSetLayout dsLayout)
{
	device_ = vulkanDevice->logicalDevice;
	descriptorPool_ = descriptorPool;
	descriptorSetLayout_ = dsLayout;
	std::array<VkDescriptorSetLayout, gltfviewer::kMaxFramesInFlight> layouts{};
	layouts.fill(dsLayout);
	VkDescriptorSetAllocateInfo allocInfo = vks::initializers::descriptorSetAllocateInfo(
		descriptorPool, layouts.data(), static_cast<uint32_t>(layouts.size()));
	VK_CHECK_RESULT(vkAllocateDescriptorSets(device_, &allocInfo, descriptorSets.data()));
	VK_CHECK_RESULT(vulkanDevice->createBuffer(
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			&uniformBuffer,
			sizeof(properties.params)));
}

void Material::dispose()
{
	for (auto& descriptorSet : descriptorSets) {
		vkSafeFreeDescriptorSets(device_, descriptorPool_, 1, descriptorSet);
	}
	uniformBuffer.destroy();
	descriptorSetLayout_ = VK_NULL_HANDLE;
	device_ = VK_NULL_HANDLE;
	descriptorPool_ = VK_NULL_HANDLE;
}

Material::Material()
{
	reset();
}

void Material::reset()
{
	mtl_flags = 0;
	properties.reset();
}

void Material::setProperties(const MaterialProperties& inProperties)
{
	properties = inProperties;
	rebuildFlags();
}

void Material::rebuildFlags()
{
	mtl_flags = 0;
	for (int i = 0; i < MATERIAL_TEXTURE_COUNT; ++i) {
		if (properties.params.getSamplerUVSet(i) >= 0) mtl_flags |= (1 << i);
	}

	int shift = MATERIAL_TEXTURE_COUNT;
	auto markFeature = [&](int binding) {
		if (properties.params.getSamplerUVSet(binding - MATERIAL_TEXTURE_FIRST_BINDING) >= -1) mtl_flags |= (1 << shift);
		shift++;
	};
	markFeature(MTL_TEX_SHEEN_COLOR_BINDING);
	markFeature(MTL_TEX_CLEARCOAT_BINDING);
	markFeature(MTL_TEX_TRANSMISSION_BINDING);
	markFeature(MTL_TEX_THICKNESS_BINDING);
	markFeature(MTL_TEX_IRIDESCENE_BINDING);
	markFeature(MTL_TEX_DIFFUSE_TRANSIMISSION_BINDING);
	markFeature(MTL_TEX_ANISOTROPY_BINDING);
	markFeature(MTL_TEX_SPECULAR_BINDING);

	if (properties.params.u_SpecularFactor != 1.0f
		|| properties.params.u_SpecularColorFactor != vec3(1.0f)
		|| hasTexture(MTL_TEX_SPECULAR_BINDING)
		|| hasTexture(MTL_TEX_SPECULAR_COLOR_BINDING)) {
		mtl_flags |= MATERIAL_SPECULAR_BIT;
	}

	if (properties.params.u_Dispersion != 0.0) mtl_flags |= MATERIAL_DISPERSION_BIT;
	if (properties.params.u_EmissiveStrength != 1.0) mtl_flags |= MATERIAL_EMISSIVE_STRENGTH_BIT;
	if (properties.params.u_Ior != 1.5) mtl_flags |= MATERIAL_IOR_BIT;
}

void Material::parseTextureTransform(int bindingIdx, const tinygltf::Value& extension)
{
	if (!extension.IsObject()) return;

	vec2 offset = vec2(0, 0);
	ExtensionReader::getValue(offset, extension, "offset");
	float rotation = 0;
	ExtensionReader::getValue(rotation, extension, "rotation");
	vec2 scale = vec2(1, 1);
	ExtensionReader::getValue(scale, extension, "scale");

	const float s = std::sin(rotation);
	const float c = std::cos(rotation);
	const glm::mat3 m_rotation = glm::mat3(
		c, -s, 0.0f,
		s, c, 0.0f,
		0.0f, 0.0f, 1.0f);
	const glm::mat3 m_scale = glm::mat3(
		scale.x, 0.0f, 0.0f,
		0.0f, scale.y, 0.0f,
		0.0f, 0.0f, 1.0f);
	const glm::mat3 m_translation = glm::mat3(
		1.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f,
		offset.x, offset.y, 1.0f);
	properties.params.getSamplerUVTransform(bindingIdx) = m_translation * m_rotation * m_scale;
}

void Material::load(tinygltf::Material& gltfMtl)
{
	reset();
	name = gltfMtl.name;

	properties.params.u_BaseColorFactor = toVec4(gltfMtl.pbrMetallicRoughness.baseColorFactor);
	parseTextureInfo(MTL_TEX_BASE_COLOR_BINDING, gltfMtl.pbrMetallicRoughness.baseColorTexture);
	properties.params.u_MetallicFactor = gltfMtl.pbrMetallicRoughness.metallicFactor;
	properties.params.u_RoughnessFactor = gltfMtl.pbrMetallicRoughness.roughnessFactor;
	parseTextureInfo(MTL_TEX_METALLIC_ROUGHNESS_BINDING, gltfMtl.pbrMetallicRoughness.metallicRoughnessTexture);

	parseTextureInfo(MTL_TEX_NORMAL_BINDING, gltfMtl.normalTexture);
	properties.params.u_NormalScale = gltfMtl.normalTexture.scale;
	parseTextureInfo(MTL_TEX_OCCLUSION_BINDING, gltfMtl.occlusionTexture);
	properties.params.u_OcclusionStrength = gltfMtl.occlusionTexture.strength;
	parseTextureInfo(MTL_TEX_EMISSIVE_BINDING, gltfMtl.emissiveTexture);
	properties.params.u_EmissiveFactor = toVec3(gltfMtl.emissiveFactor);
	properties.params.u_AlphaCutoff = gltfMtl.alphaCutoff;
	properties.doubleSided = gltfMtl.doubleSided;

	ExtensionReader rd(gltfMtl.extensions);
	rd.getExtensionValue(properties.params.u_Ior, "KHR_materials_ior", "ior");

	rd.getExtensionValue(properties.params.u_SheenColorFactor, "KHR_materials_sheen", "sheenColorFactor");
	parseTextureInfo(MTL_TEX_SHEEN_COLOR_BINDING, gltfMtl.extensions, "KHR_materials_sheen", "sheenColorTexture", true);
	rd.getExtensionValue(properties.params.u_SheenRoughnessFactor, "KHR_materials_sheen", "sheenRoughnessFactor");
	parseTextureInfo(MTL_TEX_SHEEN_ROUGHNESS_BINDING, gltfMtl.extensions, "KHR_materials_sheen", "sheenRoughnessTexture");

	rd.getExtensionValue(properties.params.u_SpecularFactor, "KHR_materials_specular", "specularFactor");
	rd.getExtensionValue(properties.params.u_SpecularColorFactor, "KHR_materials_specular", "specularColorFactor");
	parseTextureInfo(MTL_TEX_SPECULAR_BINDING, gltfMtl.extensions, "KHR_materials_specular", "specularTexture");
	parseTextureInfo(MTL_TEX_SPECULAR_COLOR_BINDING, gltfMtl.extensions, "KHR_materials_specular", "specularColorTexture");

	rd.getExtensionValue(properties.params.u_ClearcoatFactor, "KHR_materials_clearcoat", "clearcoatFactor");
	parseTextureInfo(MTL_TEX_CLEARCOAT_BINDING, gltfMtl.extensions, "KHR_materials_clearcoat", "clearcoatTexture", true);
	rd.getExtensionValue(properties.params.u_ClearcoatRoughnessFactor, "KHR_materials_clearcoat", "clearcoatRoughnessFactor");
	parseTextureInfo(MTL_TEX_CLEARCOAT_ROUGHNESS_BINDING, gltfMtl.extensions, "KHR_materials_clearcoat", "clearcoatRoughnessTexture");
	parseTextureInfo(MTL_TEX_CLEARCOAT_NORMAL_BINDING, gltfMtl.extensions, "KHR_materials_clearcoat", "clearcoatNormalTexture", &properties.params.u_ClearcoatNormalScale);

	rd.getExtensionValue(properties.params.u_TransmissionFactor, "KHR_materials_transmission", "transmissionFactor");
	parseTextureInfo(MTL_TEX_TRANSMISSION_BINDING, gltfMtl.extensions, "KHR_materials_transmission", "transmissionTexture", true);

	rd.getExtensionValue(properties.params.u_ThicknessFactor, "KHR_materials_volume", "thicknessFactor");
	parseTextureInfo(MTL_TEX_THICKNESS_BINDING, gltfMtl.extensions, "KHR_materials_volume", "thicknessTexture", true);
	rd.getExtensionValue(properties.params.u_AttenuationDistance, "KHR_materials_volume", "attenuationDistance");
	rd.getExtensionValue(properties.params.u_AttenuationColor, "KHR_materials_volume", "attenuationColor");

	rd.getExtensionValue(properties.params.u_IridescenceFactor, "KHR_materials_iridescence", "iridescenceFactor");
	parseTextureInfo(MTL_TEX_IRIDESCENE_BINDING, gltfMtl.extensions, "KHR_materials_iridescence", "iridescenceTexture", true);
	rd.getExtensionValue(properties.params.u_IridescenceIor, "KHR_materials_iridescence", "iridescenceIor");
	rd.getExtensionValue(properties.params.u_IridescenceThicknessMinimum, "KHR_materials_iridescence", "iridescenceThicknessMinimum");
	rd.getExtensionValue(properties.params.u_IridescenceThicknessMaximum, "KHR_materials_iridescence", "iridescenceThicknessMaximum");
	parseTextureInfo(MTL_TEX_IRIDESCENE_THICKNESS_BINDING, gltfMtl.extensions, "KHR_materials_iridescence", "iridescenceThicknessTexture");

	rd.getExtensionValue(properties.params.u_DiffuseTransmissionFactor, "KHR_materials_diffuse_transmission", "diffuseTransmissionFactor");
	parseTextureInfo(MTL_TEX_DIFFUSE_TRANSIMISSION_BINDING, gltfMtl.extensions, "KHR_materials_diffuse_transmission", "diffuseTransmissionTexture", true);
	rd.getExtensionValue(properties.params.u_DiffuseTransmissionColorFactor, "KHR_materials_diffuse_transmission", "diffuseTransmissionColorFactor");
	parseTextureInfo(MTL_TEX_DIFFUSE_TRANSIMISSION_COLOR_BINDING, gltfMtl.extensions, "KHR_materials_diffuse_transmission", "diffuseTransmissionColorTexture");

	float factor = 0;
	float rotation = 0;
	rd.getExtensionValue(factor, "KHR_materials_anisotropy", "anisotropyStrength");
	rd.getExtensionValue(rotation, "KHR_materials_anisotropy", "anisotropyRotation");
	properties.params.u_Anisotropy = vec3(std::cos(rotation), std::sin(rotation), factor);
	parseTextureInfo(MTL_TEX_ANISOTROPY_BINDING, gltfMtl.extensions, "KHR_materials_anisotropy", "anisotropyTexture", true);

	rd.getExtensionValue(properties.params.u_Dispersion, "KHR_materials_dispersion", "dispersion");
	rd.getExtensionValue(properties.params.u_EmissiveStrength, "KHR_materials_emissive_strength", "emissiveStrength");

	if (gltfMtl.alphaMode == "OPAQUE") properties.params.u_AlphaMode = ALPHAMODE_OPAQUE;
	else if (gltfMtl.alphaMode == "MASK") properties.params.u_AlphaMode = ALPHAMODE_MASK;
	else if (gltfMtl.alphaMode == "BLEND") properties.params.u_AlphaMode = ALPHAMODE_BLEND;

	rebuildFlags();
}

void Material::uploadParams2Gpu()
{
	VK_CHECK_RESULT(uniformBuffer.map());
	memcpy(uniformBuffer.mapped, &properties.params, sizeof(PbrMaterialUniforms));
	uniformBuffer.unmap();
}

void Material::uploadDescriptorSet2Gpu(
	const std::vector<HTexture>& textures,
	const std::array<const VkDescriptorBufferInfo*, gltfviewer::kMaxFramesInFlight>& skeletonDescriptors,
	std::vector<VkWriteDescriptorSet>& writeDescriptorSet) const
{
	for (uint32_t frameIndex = 0; frameIndex < gltfviewer::kMaxFramesInFlight; ++frameIndex) {
		const VkDescriptorSet descriptorSet = descriptorSets[frameIndex];
		if (!descriptorSet) continue;

		writeDescriptorSet.push_back(vks::initializers::writeDescriptorSet(
			descriptorSet,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			MATERIAL_BINDING,
			const_cast<VkDescriptorBufferInfo*>(&uniformBuffer.descriptor)));

		if (skeletonDescriptors[frameIndex]) {
			writeDescriptorSet.push_back(vks::initializers::writeDescriptorSet(
				descriptorSet,
				VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
				SKELETON_BINDING,
				const_cast<VkDescriptorBufferInfo*>(skeletonDescriptors[frameIndex])));
		}

		for (int i = 0; i < int(properties.textureIndexs.size()); ++i) {
			const int textureIndex = properties.textureIndexs[i];
			if (textureIndex < 0 || textureIndex >= int(textures.size())) continue;

			const HTexture& textureHandle = textures[textureIndex];
			const vks::Texture2D* image = textureHandle.get();
			if (!image) continue;
			const int binding = MATERIAL_TEXTURE_FIRST_BINDING + i;
			const bool hasSRGB = image->hasSRGBView()
				&& (binding == MTL_TEX_BASE_COLOR_BINDING
					|| binding == MTL_TEX_SHEEN_COLOR_BINDING
					|| binding == MTL_TEX_CLEARCOAT_BINDING
					|| binding == MTL_TEX_SPECULAR_COLOR_BINDING);

			VkDescriptorImageInfo* imageDescriptor = hasSRGB ? (VkDescriptorImageInfo*)&image->sRGBDescriptor : (VkDescriptorImageInfo*)&image->descriptor;
			writeDescriptorSet.push_back(vks::initializers::writeDescriptorSet(descriptorSet, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, binding, imageDescriptor));
		}
	}
}

VkDescriptorSet Material::getDescriptorSet(uint32_t frameIndex) const
{
	const uint32_t safeFrameIndex = frameIndex % gltfviewer::kMaxFramesInFlight;
	return descriptorSets[safeFrameIndex];
}

bool Material::hasTexture(int binding) const
{
	return properties.params.getSamplerUVSet(binding - MATERIAL_TEXTURE_FIRST_BINDING) >= 0;
}

MaterialFactory::MaterialFactory(vks::VulkanDevice* vulkanDevice, VkDescriptorPool descriptorPool)
{
	vulkanDevice_ = vulkanDevice;
	device_ = vulkanDevice_->logicalDevice;
	descriptorPool_ = descriptorPool;

	std::vector<VkDescriptorSetLayoutBinding> setLayoutBinding_Material = {
		vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_FRAGMENT_BIT, MATERIAL_BINDING),
		vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_VERTEX_BIT, SKELETON_BINDING),
	};
	for (int binding = MATERIAL_TEXTURE_FIRST_BINDING; binding <= MATERIAL_TEXTURE_LAST_BINDING; binding++) {
		setLayoutBinding_Material.push_back(vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, binding));
	}
	VkDescriptorSetLayoutCreateInfo descriptorSetLayoutCI_Matrices = vks::initializers::descriptorSetLayoutCreateInfo(setLayoutBinding_Material.data(), setLayoutBinding_Material.size());

	VkDescriptorSetLayoutBindingFlagsCreateInfo dsLayoutBindingFCInfo = {};
	std::vector<VkDescriptorBindingFlags> bindingFlags;
	bindingFlags.push_back(0);
	bindingFlags.push_back(0);
	for (int i = 2; i < int(setLayoutBinding_Material.size()); ++i) {
		bindingFlags.push_back(VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT);
	}
	dsLayoutBindingFCInfo.bindingCount = uint32_t(bindingFlags.size());
	dsLayoutBindingFCInfo.pBindingFlags = bindingFlags.data();
	dsLayoutBindingFCInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
	descriptorSetLayoutCI_Matrices.pNext = &dsLayoutBindingFCInfo;

	VK_CHECK_RESULT(vkCreateDescriptorSetLayout(device_, &descriptorSetLayoutCI_Matrices, nullptr, &descriptorSetLayout_));
}

void MaterialFactory::destroy()
{
	vkSafeDestroyDescriptorSetLayout(device_, descriptorSetLayout_, nullptr);
}

Material MaterialFactory::createMaterial(tinygltf::Material& gltfMtl)
{
	Material mtl;
	mtl.load(gltfMtl);
	mtl.createHardware(vulkanDevice_, descriptorPool_, descriptorSetLayout_);
	mtl.uploadParams2Gpu();
	return mtl;
}

Material MaterialFactory::createDefaultMaterial(const std::string& presetName)
{
	Material mtl;
	mtl.setProperties(MaterialProperties::createPreset(presetName));
	mtl.createHardware(vulkanDevice_, descriptorPool_, descriptorSetLayout_);
	mtl.uploadParams2Gpu();
	return mtl;
}
