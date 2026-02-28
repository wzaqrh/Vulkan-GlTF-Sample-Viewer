#pragma once
#include "gltfShaderStruct.h"
#include "GltfReadUtils.h"
#include "SceneResourceHandle.h"
#include "GLTFConfig.h"
#include "uuid.h"
#include <algorithm>

using MaterialFlag = unsigned;

struct MaterialProperties
{
	gltfviewer::Uuid id;
	PbrMaterialUniforms params{};
	std::array<int, MATERIAL_TEXTURE_COUNT> textureIndexs{};
	bool doubleSided = false;

	void reset();
	static MaterialProperties createDefault();
	static MaterialProperties createPreset(const std::string& presetName);
};

class Material 
{
public:
	MaterialFlag mtl_flags = 0;
	std::string name;

	MaterialProperties properties;

	std::array<VkDescriptorSet, gltfviewer::kMaxFramesInFlight> descriptorSets{};
	vks::Buffer uniformBuffer;
	VkDevice device_ = VK_NULL_HANDLE;
	VkDescriptorPool descriptorPool_ = VK_NULL_HANDLE;
	VkDescriptorSetLayout descriptorSetLayout_ = VK_NULL_HANDLE;

public:
	Material();
	void reset();
	void load(tinygltf::Material& gltfMtl);
	void setProperties(const MaterialProperties& properties);
	
	void createHardware(vks::VulkanDevice* vulkanDevice, VkDescriptorPool descriptorPool, VkDescriptorSetLayout dsLayout);
	void dispose();

	void uploadParams2Gpu();
	void uploadDescriptorSet2Gpu(
		const std::vector<HTexture>& textures,
		const std::array<const VkDescriptorBufferInfo*, gltfviewer::kMaxFramesInFlight>& skeletonDescriptors,
		std::vector<VkWriteDescriptorSet>& writeParams) const;
	VkDescriptorSet getDescriptorSet(uint32_t frameIndex) const;

	bool hasTexture(int binding) const;
private:
	void rebuildFlags();
	void parseTextureTransform(int bindingIdx, const tinygltf::Value& extension);
	template<class TextureInfo> void parseTextureInfo(int bindingIdx, TextureInfo& texInfo)
	{
		bindingIdx -= MATERIAL_TEXTURE_FIRST_BINDING;

		properties.textureIndexs[bindingIdx] = texInfo.index;
		properties.params.getSamplerUVSet(bindingIdx) = (texInfo.index >= 0) ? texInfo.texCoord : -1;
		properties.params.getSamplerTexIndex(bindingIdx) = std::max(texInfo.index, 0);
		parseTextureTransform(bindingIdx, texInfo.extensions["KHR_texture_transform"]);
	}
	void parseTextureInfo(int bindingIdx, tinygltf::ExtensionMap& extensions, const std::string& extensionKey, const std::string& textureKey, bool checkEnable = false, float* pScaleFactor = nullptr)
	{
		if (!extensions.count(extensionKey)) return;
		auto& extension = extensions[extensionKey];

		bindingIdx -= MATERIAL_TEXTURE_FIRST_BINDING;
		if (checkEnable) properties.params.getSamplerUVSet(bindingIdx) = std::max(properties.params.getSamplerUVSet(bindingIdx), -1);

		if (!extension.Has(textureKey)) return;
		const auto& texInfo = extension.Get(textureKey);

		ExtensionReader::getValue(properties.textureIndexs[bindingIdx], texInfo, "index");
		properties.params.getSamplerTexIndex(bindingIdx) = std::max(properties.textureIndexs[bindingIdx], 0);
		if (!ExtensionReader::getValue(properties.params.getSamplerUVSet(bindingIdx), texInfo, "texCoord")) {
			properties.params.getSamplerUVSet(bindingIdx) = 0;
		}
		if (pScaleFactor) {
			*pScaleFactor = 1;
			ExtensionReader::getValue(*pScaleFactor, texInfo, "scale");
		}
		if (texInfo.Has("extensions")) {
			const auto& texExtension = texInfo.Get("extensions");
			parseTextureTransform(bindingIdx, texExtension.Get("KHR_texture_transform"));
		}
	}
};

class MaterialFactory
{
	vks::VulkanDevice* vulkanDevice_ = nullptr;
	VkDevice device_ = VK_NULL_HANDLE;
	VkDescriptorPool descriptorPool_ = VK_NULL_HANDLE;
	VkDescriptorSetLayout descriptorSetLayout_ = VK_NULL_HANDLE;

public:
	MaterialFactory(vks::VulkanDevice* vulkanDevice, VkDescriptorPool descriptorPool);
	~MaterialFactory() { destroy(); }
	void destroy();
	Material createMaterial(tinygltf::Material& gltfMtl);
	Material createDefaultMaterial(const std::string& presetName = "matte");

	VkDescriptorSetLayout getDescriptorSetLayout() const { return descriptorSetLayout_; }
};
using MaterialFactoryPtr = std::shared_ptr<MaterialFactory>;
