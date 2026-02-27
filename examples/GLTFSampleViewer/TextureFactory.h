#pragma once
#include "GltfShaderStruct.h"
#include <vector>

class TextureFactory
{
public:
	bool createFromGltf(
		vks::VulkanDevice* vulkanDevice,
		VkQueue queue,
		tinygltf::Model& input,
		std::vector<vks::Texture2D>& outTextures) const;

	void destroyTextures(std::vector<vks::Texture2D>& textures) const;
};
