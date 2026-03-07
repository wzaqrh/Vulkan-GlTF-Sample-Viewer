#include "Light.h"
#include "GltfReadUtils.h"

static void resetLightUniform(Light& lightParam)
{
	lightParam.direction = vec3(0, 0, 1);
	lightParam.color = vec3(1, 1, 1);
	lightParam.intensity = 1;
	lightParam.range = -1;
	lightParam.type = LightType_Directional;
	lightParam.innerConeCos = cos(0);
	lightParam.outerConeCos = cos(M_PI / 4);
}
Light1::Light1(Light* p)
{
	param = p;
	resetLightUniform(*param);
}

/**
 * LightManager
 */
LightManager::LightManager(vks::VulkanDevice* vulkanDevice, VkDescriptorPool descriptorPool)
{
	vulkanDevice_ = vulkanDevice;
	device_ = vulkanDevice_->logicalDevice;
	descriptorPool_ = descriptorPool;

	params.u_LightCount = 0;
	params.u_ShadowEnabled = 0;
	params.u_ShadowCascadeCount = 1;
	params.u_ShadowPcfQuality = SHADOW_PCF_QUALITY_MEDIUM;
	params.u_ShadowCascadeBlend = 0.0f;
	params.u_ShadowBias = 0.0008f;
	params.u_ShadowNormalBias = 0.0020f;
	params.u_ShadowPcfRadius = 1.0f;
	params.u_ShadowRpdb = 1.0f;
	params.u_ShadowMaxDistance = 100.0f;
	params.u_ShadowSplitLambda = 0.6f;
	params.u_ShadowVsmMinVariance = 0.00002f;
	params.u_ShadowVsmLightBleedReduction = 0.2f;
	params.u_ShadowPadding_0 = 0.0f;
	params.u_ShadowPadding_1 = 0.0f;
	params.u_ShadowPadding_2 = 0.0f;
	params.u_ShadowCascadeSplits = glm::vec4(100.0f);
	params.u_ShadowCascadeBiasScale = glm::vec4(1.0f);
	for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
		params.u_ShadowViewProjection[i] = glm::mat4(1.0f);
	}
	shadowMapDesc_ = {};
	fallbackShadowMapDesc_ = {};
	createFallbackShadowMap();
	if (fallbackShadowMapDesc_.imageView && fallbackShadowMapDesc_.sampler) {
		shadowMapDesc_ = fallbackShadowMapDesc_;
		shadowMapDesc_.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	}
	{
		std::vector<VkDescriptorSetLayoutBinding> setLayoutBinding_Light;
		setLayoutBinding_Light.push_back(vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_FRAGMENT_BIT, LIGHT_BINDING));
		setLayoutBinding_Light.push_back(vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, LIGHT_SHADOWMAP_BINDING));
		VkDescriptorSetLayoutCreateInfo descriptorSetLayoutCI_Params = vks::initializers::descriptorSetLayoutCreateInfo(setLayoutBinding_Light.data(), setLayoutBinding_Light.size());
		VK_CHECK_RESULT(vkCreateDescriptorSetLayout(device_, &descriptorSetLayoutCI_Params, nullptr, &descriptorSetLayout));

		std::array<VkDescriptorSetLayout, kMaxFramesInFlight> layouts{};
		layouts.fill(descriptorSetLayout);
		VkDescriptorSetAllocateInfo allocInfo = vks::initializers::descriptorSetAllocateInfo(descriptorPool_, layouts.data(), kMaxFramesInFlight);
		VK_CHECK_RESULT(vkAllocateDescriptorSets(device_, &allocInfo, descriptorSets_.data()));

		for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
			VK_CHECK_RESULT(vulkanDevice->createBuffer(
				VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
				VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
				&storageBuffers_[i],
				sizeof(params)));
		}
	}
}
LightManager::~LightManager()
{
	destroy();
}
void LightManager::destroy()
{
	for (auto& descriptorSet : descriptorSets_) {
		vkSafeFreeDescriptorSets(device_, descriptorPool_, 1, descriptorSet);
	}
	vkSafeDestroyDescriptorSetLayout(device_, descriptorSetLayout);
	for (auto& storageBuffer : storageBuffers_) {
		storageBuffer.destroy();
	}
	destroyFallbackShadowMap();
}
void LightManager::reset()
{
	removeAllLights();
}

void LightManager::load(tinygltf::Model& gltfMdl)
{
	reset();
	for (int i = 0; i < std::min((int)gltfMdl.lights.size(), LIGHT_COUNT); ++i) 
	{
		createLight();

		const auto& srcLgt = gltfMdl.lights[i];
		auto& dstLgt = params.u_Lights[i];
		dstLgt.color = toVec3(srcLgt.color);

		dstLgt.range = srcLgt.range;
		dstLgt.intensity = srcLgt.intensity;
		dstLgt.innerConeCos = cos(srcLgt.spot.innerConeAngle);
		dstLgt.outerConeCos = cos(srcLgt.spot.outerConeAngle);
		dstLgt.type = 0;
		if (srcLgt.type == "directional") dstLgt.type = LightType_Directional;
		else if (srcLgt.type == "point") dstLgt.type = LightType_Point;
		else if (srcLgt.type == "spot") dstLgt.type = LightType_Spot;

		auto iter = std::find_if(gltfMdl.nodes.begin(), gltfMdl.nodes.end(), [&srcLgt](const tinygltf::Node& node) {
			return node.name == srcLgt.name;
		});
		if (iter != gltfMdl.nodes.end()) {
			auto& node = *iter;
			glm::quat rot = toQuat(node.rotation);
			dstLgt.direction = toVec4(rot * glm::vec3(0,0,-1));
			dstLgt.position = toVec3(node.translation);
		}
	}
	if (params.u_LightCount == 0)
	{
		createDefaultLights();
	}

	uploadParams2Gpu();
}
void LightManager::createDefaultLights()
{
	removeAllLights();

	params.u_LightCount = 2;
	auto& lightKey = params.u_Lights[0];
	auto& lightFill = params.u_Lights[1];
	resetLightUniform(lightKey);
	resetLightUniform(lightFill);

	lightKey.type = LightType_Directional;
	lightKey.direction = toVec4(glm::quat(0.8535534, -0.3535534, -0.353553385, -0.146446586) * glm::vec3(0, 0, -1));

	lightFill.intensity = 0.5;
	lightFill.type = LightType_Directional;
	lightFill.direction = toVec4(glm::quat(-0.353553444, -0.8535534, 0.146446645, -0.353553325) * glm::vec3(0, 0, -1));
}

void LightManager::removeAllLights()
{
	lights_.clear();
	params.u_LightCount = 0;
}
LightPtr LightManager::createLight(int lightType /*= LightType_Directional*/)
{
	if (params.u_LightCount >= LIGHT_COUNT) return nullptr;

	LightPtr light = std::make_shared<Light1>(&params.u_Lights[params.u_LightCount]);
	lights_.push_back(light);
	params.u_LightCount++;
	return light;
}

void LightManager::setFrameIndex(uint32_t frameIndex)
{
	frameIndex_ = frameIndex % kMaxFramesInFlight;
}

VkDescriptorSet LightManager::getDescriptorSet() const
{
	return descriptorSets_[frameIndex_];
}

const vks::Buffer& LightManager::getStorageBuffer() const
{
	return storageBuffers_[frameIndex_];
}

void LightManager::uploadParams2Gpu()
{
	auto& storageBuffer = storageBuffers_[frameIndex_];
	VK_CHECK_RESULT(storageBuffer.map());
	memcpy(storageBuffer.mapped, &params, sizeof(params));
	storageBuffer.unmap();
}
void LightManager::setShadowMap(VkImageView shadowView, VkSampler shadowSampler, VkImageLayout imageLayout)
{
	if (shadowView && shadowSampler) {
		shadowMapDesc_.imageView = shadowView;
		shadowMapDesc_.sampler = shadowSampler;
		shadowMapDesc_.imageLayout = imageLayout;
		params.u_ShadowEnabled = 1;
	} else {
		shadowMapDesc_ = fallbackShadowMapDesc_;
		shadowMapDesc_.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		params.u_ShadowEnabled = 0;
	}
}
void LightManager::uploadDescriptorSet2Gpu(std::vector<VkWriteDescriptorSet>& writeDescriptorSet)
{
	for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
		writeDescriptorSet.push_back(vks::initializers::writeDescriptorSet(
			descriptorSets_[i],
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			LIGHT_BINDING,
			&storageBuffers_[i].descriptor));
		if (shadowMapDesc_.imageView && shadowMapDesc_.sampler) {
			writeDescriptorSet.push_back(vks::initializers::writeDescriptorSet(
				descriptorSets_[i],
				VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
				LIGHT_SHADOWMAP_BINDING,
				&shadowMapDesc_));
		}
	}
}

bool LightManager::createFallbackShadowMap()
{
	if (!device_ || !vulkanDevice_) return false;
	if (fallbackShadowView_ && fallbackShadowSampler_) return true;

	VkImageCreateInfo imageInfo = vks::initializers::imageCreateInfo();
	imageInfo.imageType = VK_IMAGE_TYPE_2D;
	imageInfo.format = VK_FORMAT_R8G8B8A8_UNORM;
	imageInfo.extent = { 1, 1, 1 };
	imageInfo.mipLevels = 1;
	imageInfo.arrayLayers = 1;
	imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
	imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
	imageInfo.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
	imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	VK_CHECK_RESULT(vkCreateImage(device_, &imageInfo, nullptr, &fallbackShadowImage_));

	VkMemoryRequirements memReq{};
	vkGetImageMemoryRequirements(device_, fallbackShadowImage_, &memReq);
	VkMemoryAllocateInfo memAllocInfo = vks::initializers::memoryAllocateInfo();
	memAllocInfo.allocationSize = memReq.size;
	memAllocInfo.memoryTypeIndex = vulkanDevice_->getMemoryType(memReq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	VK_CHECK_RESULT(vkAllocateMemory(device_, &memAllocInfo, nullptr, &fallbackShadowMemory_));
	VK_CHECK_RESULT(vkBindImageMemory(device_, fallbackShadowImage_, fallbackShadowMemory_, 0));

	VkImageViewCreateInfo viewInfo = vks::initializers::imageViewCreateInfo();
	viewInfo.image = fallbackShadowImage_;
	viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
	viewInfo.format = VK_FORMAT_R8G8B8A8_UNORM;
	viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	viewInfo.subresourceRange.baseMipLevel = 0;
	viewInfo.subresourceRange.levelCount = 1;
	viewInfo.subresourceRange.baseArrayLayer = 0;
	viewInfo.subresourceRange.layerCount = 1;
	VK_CHECK_RESULT(vkCreateImageView(device_, &viewInfo, nullptr, &fallbackShadowView_));

	VkSamplerCreateInfo samplerCI = vks::initializers::samplerCreateInfo();
	samplerCI.magFilter = VK_FILTER_LINEAR;
	samplerCI.minFilter = VK_FILTER_LINEAR;
	samplerCI.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
	samplerCI.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	samplerCI.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	samplerCI.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	samplerCI.maxAnisotropy = 1.0f;
	samplerCI.compareEnable = VK_FALSE;
	samplerCI.minLod = 0.0f;
	samplerCI.maxLod = 1.0f;
	samplerCI.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
	VK_CHECK_RESULT(vkCreateSampler(device_, &samplerCI, nullptr, &fallbackShadowSampler_));

	VkQueue graphicsQueue = VK_NULL_HANDLE;
	vkGetDeviceQueue(device_, vulkanDevice_->queueFamilyIndices.graphics, 0, &graphicsQueue);
	if (graphicsQueue) {
		VkCommandBuffer cmd = vulkanDevice_->createCommandBuffer(VK_COMMAND_BUFFER_LEVEL_PRIMARY, true);
		VkImageMemoryBarrier barrier = vks::initializers::imageMemoryBarrier();
		barrier.srcAccessMask = 0;
		barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
		barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		barrier.image = fallbackShadowImage_;
		barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		barrier.subresourceRange.baseMipLevel = 0;
		barrier.subresourceRange.levelCount = 1;
		barrier.subresourceRange.baseArrayLayer = 0;
		barrier.subresourceRange.layerCount = 1;
		vkCmdPipelineBarrier(
			cmd,
			VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
			0,
			0, nullptr,
			0, nullptr,
			1, &barrier);
		vulkanDevice_->flushCommandBuffer(cmd, graphicsQueue, true);
	}

	fallbackShadowMapDesc_.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	fallbackShadowMapDesc_.imageView = fallbackShadowView_;
	fallbackShadowMapDesc_.sampler = fallbackShadowSampler_;
	return true;
}

void LightManager::destroyFallbackShadowMap()
{
	vkSafeDestroySampler(device_, fallbackShadowSampler_, nullptr);
	vkSafeDestroyImageView(device_, fallbackShadowView_, nullptr);
	vkSafeDestroyImage(device_, fallbackShadowImage_, nullptr);
	vkSafeFreeMemory(device_, fallbackShadowMemory_, nullptr);
	fallbackShadowMapDesc_ = {};
}


