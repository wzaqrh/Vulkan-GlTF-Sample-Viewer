#include "TextureFactory.h"
#include "GltfReadUtils.h"
#include "ResourceUuid.h"

namespace
{
std::string extractFileName(const std::string& path)
{
	const size_t slashPos = path.find_last_of("/\\");
	if (slashPos == std::string::npos) return path;
	if (slashPos + 1 >= path.size()) return path;
	return path.substr(slashPos + 1);
}

std::string buildTextureDebugName(const tinygltf::Texture& gltfTexture, const tinygltf::Image& gltfImage, size_t textureIndex)
{
	if (!gltfTexture.name.empty()) return gltfTexture.name;
	if (!gltfImage.name.empty()) return gltfImage.name;
	if (!gltfImage.uri.empty()) return extractFileName(gltfImage.uri);
	return "Texture " + std::to_string(textureIndex);
}
}

void TextureFactory::destroyTextures(std::vector<vks::Texture2D>& textures) const
{
	for (auto& texture : textures) {
		texture.destroy();
	}
	textures.clear();
}

bool TextureFactory::createFromGltf(
	vks::VulkanDevice* vulkanDevice,
	VkQueue queue,
	tinygltf::Model& input,
	std::vector<vks::Texture2D>& outTextures,
	vks::VulkanCommand* uploadCommand) const
{
	if (!vulkanDevice) return false;

	destroyTextures(outTextures);
	outTextures.resize(input.textures.size());
	for (size_t i = 0; i < input.textures.size(); ++i) {
		tinygltf::Texture& gltfTexture = input.textures[i];
		const int imageIndex = gltfTexture.source;
		if (imageIndex < 0 || imageIndex >= int(input.images.size())) continue;

		tinygltf::Image& glTFImage = input.images[imageIndex];
		if (glTFImage.image.empty()) continue;

		unsigned char* buffer = nullptr;
		VkDeviceSize bufferSize = 0;
		bool deleteBuffer = false;
		// 统一扩成 RGBA，避免设备不支持 RGB 纹理格式导致创建失败。
		if (glTFImage.component == 3) {
			bufferSize = glTFImage.width * glTFImage.height * 4;
			buffer = new unsigned char[bufferSize];
			unsigned char* rgba = buffer;
			unsigned char* rgb = glTFImage.image.data();
			for (size_t px = 0; px < glTFImage.width * glTFImage.height; ++px) {
				memcpy(rgba, rgb, sizeof(unsigned char) * 3);
				rgba += 4;
				rgb += 3;
			}
			deleteBuffer = true;
		}
		else {
			buffer = glTFImage.image.data();
			bufferSize = glTFImage.image.size();
		}

		vks::Texture2D::SamplerOption samplerOpt;
		const int samplerIndex = gltfTexture.sampler;
		if (samplerIndex >= 0 && samplerIndex < int(input.samplers.size())) {
			tinygltf::Sampler& gltfSampler = input.samplers[samplerIndex];
			OglToVulkan::convertSamplerWrap(gltfSampler.wrapS, samplerOpt.addressModeU);
			OglToVulkan::convertSamplerWrap(gltfSampler.wrapT, samplerOpt.addressModeV);
			OglToVulkan::convertSamplerWrap(gltfSampler.wrapR, samplerOpt.addressModeW);
			OglToVulkan::convertSamplerFilter(gltfSampler.magFilter, samplerOpt.magFilter, samplerOpt.mipmapMode);
			OglToVulkan::convertSamplerFilter(gltfSampler.minFilter, samplerOpt.minFilter, samplerOpt.mipmapMode);
		}

		outTextures[i].fromBuffer(
			buffer,
			bufferSize,
			VK_FORMAT_R8G8B8A8_UNORM,
			glTFImage.width,
			glTFImage.height,
			vulkanDevice,
			queue,
			VK_IMAGE_USAGE_SAMPLED_BIT,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
			true,
			samplerOpt,
			true,
			uploadCommand);
		outTextures[i].id = createResourceUuid();
		outTextures[i].debugName = buildTextureDebugName(gltfTexture, glTFImage, i);

		if (deleteBuffer) delete[] buffer;
	}
	return true;
}
