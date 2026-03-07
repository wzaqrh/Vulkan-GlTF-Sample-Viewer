#pragma once
#include "GltfShaderStruct.h"
#include "GLTFConfig.h"
#include <array>

class Light1
{
	Light* param = nullptr;
public:
	Light1(Light* p);

	void setColor(vec3 color) { param->color = color; }
	vec3 getColor() const { return param->color; }
	
	void setIntensity(float intensity) { param->intensity = intensity; }
	float getIntensity() const { return param->intensity; }

	void setPosition(vec3 pos) { param->position = pos; }
	vec3 getPosition() const { return param->position; }

	void setDirection(vec3 pos) { param->direction = pos; }
	vec3 getDirection() const { return param->direction; }

	int setLightType(int type) { param->type = type; }
	int getLightType() const { return param->type; }
};
using LightPtr = std::shared_ptr<Light1>;

class LightManager
{
	static constexpr uint32_t kMaxFramesInFlight = gltfviewer::kMaxFramesInFlight;

	vks::VulkanDevice* vulkanDevice_ = nullptr;
	VkDevice device_ = VK_NULL_HANDLE;
	VkDescriptorPool descriptorPool_ = VK_NULL_HANDLE;

	std::vector<LightPtr> lights_;
	VkDescriptorImageInfo shadowMapDesc_{};
	VkDescriptorImageInfo fallbackShadowMapDesc_{};
	VkImage fallbackShadowImage_ = VK_NULL_HANDLE;
	VkDeviceMemory fallbackShadowMemory_ = VK_NULL_HANDLE;
	VkImageView fallbackShadowView_ = VK_NULL_HANDLE;
	VkSampler fallbackShadowSampler_ = VK_NULL_HANDLE;
	uint32_t frameIndex_ = 0;
	bool createFallbackShadowMap();
	void destroyFallbackShadowMap();
public:
	LightUniforms params{};

	VkDescriptorSetLayout descriptorSetLayout;
	std::array<VkDescriptorSet, kMaxFramesInFlight> descriptorSets_{};
	std::array<vks::Buffer, kMaxFramesInFlight> storageBuffers_{};

public:
	LightManager(vks::VulkanDevice* vulkanDevice, VkDescriptorPool descriptorPool);
	~LightManager();
	void reset();
	void destroy();
	void load(tinygltf::Model& gltfMdl);

	void createDefaultLights();
	LightPtr createLight(int lightType = LightType_Directional);
	void removeAllLights();
	void setFrameIndex(uint32_t frameIndex);
	VkDescriptorSet getDescriptorSet() const;
	const vks::Buffer& getStorageBuffer() const;

	void uploadParams2Gpu();
	void setShadowMap(VkImageView shadowView, VkSampler shadowSampler, VkImageLayout imageLayout);
	void uploadDescriptorSet2Gpu(std::vector<VkWriteDescriptorSet>& writeParams);
};
using LightManagerPtr = std::shared_ptr<LightManager>;
