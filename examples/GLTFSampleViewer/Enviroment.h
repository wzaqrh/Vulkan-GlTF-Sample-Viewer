#pragma once
#include "GltfShaderStruct.h"
#include "GLTFConfig.h"
#include <array>

namespace vks
{
class CommandTaskManager;
}

class AnimatedModel;
struct EnviromentImagesPath 
{
	std::string lambertEnvPath;
	std::string ggxEnvPath;
	std::string ggxLutPath;
	std::string charlieEnvPath;
	std::string charlieLutPath;
	std::string sheenLutPath;
};

struct EnvTransmissionSource
{
	VkImage image = VK_NULL_HANDLE;
	VkFormat format = VK_FORMAT_UNDEFINED;
	VkImageLayout imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
};

class Enviroment
{
	static constexpr uint32_t kMaxFramesInFlight = gltfviewer::kMaxFramesInFlight;

	vks::VulkanDevice* vulkanDevice_ = nullptr;
	VkDevice device_ = VK_NULL_HANDLE;
	VkDescriptorPool descriptorPool_ = VK_NULL_HANDLE;
	VkQueue queue_ = VK_NULL_HANDLE;
	vks::CommandTaskManager* commandTaskManager_ = nullptr;
	uint32_t frameIndex_ = 0;

	EnviromentUniforms params{};
public:
	int environmentRotation = 90;
	float envIntensity = 1;
	bool environmentBlur = true;

	VkDescriptorSetLayout descriptorSetLayout;
	std::array<VkDescriptorSet, kMaxFramesInFlight> descriptorSets_{};
	std::array<vks::Buffer, kMaxFramesInFlight> uniformBuffers_{};

	vks::Texture2D imageGGXLut, imageCharlieLut, imageSheenELut;
	vks::TextureCubeMap imageLambertEnv, imageGGXEnv, imageCharlieEnv;
	VkDescriptorImageInfo transmissionTexture_ = { VK_NULL_HANDLE, VK_NULL_HANDLE };
public:
	Enviroment(vks::VulkanDevice* vulkanDevice, VkDescriptorPool descriptorPool, VkQueue queue, vks::CommandTaskManager* commandTaskManager);
	~Enviroment();
	void reset();
	void load(EnviromentImagesPath imagePaths, const EnvTransmissionSource* transmissionSource = nullptr);
	void destroy();
	void setFrameIndex(uint32_t frameIndex);
	VkDescriptorSet getDescriptorSet() const;
	const vks::Buffer& getUniformBuffer() const;

	void uploadParams2Gpu();
	void uploadDescriptorSet2Gpu(std::vector<VkWriteDescriptorSet>& writeParams);
};
using EnviromentPtr = std::shared_ptr<Enviroment>;
