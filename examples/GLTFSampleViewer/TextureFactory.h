#pragma once
#include "GltfShaderStruct.h"
#include <vector>

namespace vks
{
class VulkanCommand;
}

class TextureFactory
{
public:
	bool createFromGltf(
		vks::VulkanDevice* vulkanDevice,
		VkQueue queue,
		tinygltf::Model& input,
		std::vector<vks::Texture2D>& outTextures,
		vks::VulkanCommand* uploadCommand = nullptr) const;

	void destroyTextures(std::vector<vks::Texture2D>& textures) const;
};
