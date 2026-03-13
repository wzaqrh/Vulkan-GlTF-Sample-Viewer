#include "VulkanGLTFSampleViewer.h"
#include "TimeProfile.h"
#include "frustum.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace
{
struct ShadowBlurPushConst
{
	glm::vec2 texelSize;
	glm::ivec2 misc;
};

float roundToStep(float value, float step)
{
	if (step <= 0.0f) return value;
	return std::round(value / step) * step;
}

void applyTexelSnapping(float& left, float& right, float& bottom, float& top, uint32_t shadowMapSize)
{
	if (shadowMapSize == 0) return;
	const float width = right - left;
	const float height = top - bottom;
	if (width <= 0.0f || height <= 0.0f) return;

	const float texelX = width / static_cast<float>(shadowMapSize);
	const float texelY = height / static_cast<float>(shadowMapSize);
	const float centerX = (left + right) * 0.5f;
	const float centerY = (bottom + top) * 0.5f;
	const float snappedCenterX = roundToStep(centerX, texelX);
	const float snappedCenterY = roundToStep(centerY, texelY);

	left = snappedCenterX - width * 0.5f;
	right = snappedCenterX + width * 0.5f;
	bottom = snappedCenterY - height * 0.5f;
	top = snappedCenterY + height * 0.5f;
}

void applyShadowZHysteresis(
	float candidateNearDepth,
	float candidateFarDepth,
	float deadZoneRatio,
	float nearTightenRatio,
	float farTightenRatio,
	float nearTightenMinStep,
	float farTightenMinStep,
	bool& valid,
	float& historyNearDepth,
	float& historyFarDepth,
	float& outNearDepth,
	float& outFarDepth)
{
	candidateNearDepth = std::max(0.0f, candidateNearDepth);
	candidateFarDepth = std::max(candidateNearDepth + 0.01f, candidateFarDepth);
	if (!valid) {
		valid = true;
		historyNearDepth = candidateNearDepth;
		historyFarDepth = candidateFarDepth;
		outNearDepth = candidateNearDepth;
		outFarDepth = candidateFarDepth;
		return;
	}

	const float depthSpan = std::max(1.0f, candidateFarDepth - candidateNearDepth);
	const float deadZone = std::max(0.001f, depthSpan * std::max(0.0f, deadZoneRatio));
	const float nearTightenStep = std::max(std::max(0.0f, nearTightenMinStep), depthSpan * std::max(0.0f, nearTightenRatio));
	const float farTightenStep = std::max(std::max(0.0f, farTightenMinStep), depthSpan * std::max(0.0f, farTightenRatio));

	float stabilizedNear = candidateNearDepth;
	float stabilizedFar = candidateFarDepth;

	if (std::abs(candidateNearDepth - historyNearDepth) <= deadZone) stabilizedNear = historyNearDepth;
	else if (candidateNearDepth > historyNearDepth) stabilizedNear = std::min(candidateNearDepth, historyNearDepth + nearTightenStep);

	if (std::abs(candidateFarDepth - historyFarDepth) <= deadZone) stabilizedFar = historyFarDepth;
	else if (candidateFarDepth < historyFarDepth) stabilizedFar = std::max(candidateFarDepth, historyFarDepth - farTightenStep);

	if (stabilizedFar <= stabilizedNear + 0.01f) stabilizedFar = stabilizedNear + 0.01f;

	historyNearDepth = stabilizedNear;
	historyFarDepth = stabilizedFar;
	outNearDepth = stabilizedNear;
	outFarDepth = stabilizedFar;
}

void buildCascadeSplits(float nearClip, float farClip, uint32_t cascadeCount, float lambda, std::array<float, SHADOW_CASCADE_MAX>& outSplits)
{
	lambda = std::clamp(lambda, 0.0f, 1.0f);
	for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
		outSplits[i] = farClip;
	}
	for (uint32_t i = 0; i < cascadeCount; ++i) {
		const float p = float(i + 1) / float(cascadeCount);
		const float logSplit = nearClip * std::pow(farClip / nearClip, p);
		const float uniSplit = nearClip + (farClip - nearClip) * p;
		outSplits[i] = std::clamp(glm::mix(uniSplit, logSplit, lambda), nearClip, farClip);
	}
}

bool computeViewDepthRange(const BoundingBox& bbox, const glm::mat4& viewMatrix, float& outMinDepth, float& outMaxDepth)
{
	if (!bbox) return false;

	float minDepth = std::numeric_limits<float>::max();
	float maxDepth = -std::numeric_limits<float>::max();
	const auto corners = bbox.corners();
	for (const auto& p : corners) {
		const glm::vec4 v = viewMatrix * glm::vec4(p, 1.0f);
		const float depth = -v.z;
		minDepth = std::min(minDepth, depth);
		maxDepth = std::max(maxDepth, depth);
	}

	outMinDepth = minDepth;
	outMaxDepth = maxDepth;
	return true;
}

float estimateShadowMaxDistanceFromSceneBounds(const BoundingBox& sceneBounds, const glm::mat4& viewMatrix, float nearClip, float fallbackDistance)
{
	if (!sceneBounds) return fallbackDistance;

	float minDepth = 0.0f;
	float maxDepth = 0.0f;
	if (!computeViewDepthRange(sceneBounds, viewMatrix, minDepth, maxDepth)) return fallbackDistance;
	if (maxDepth <= nearClip) return fallbackDistance;

	const float clampedNear = std::max(nearClip, minDepth);
	const float depthSpan = std::max(1.0f, maxDepth - clampedNear);
	const float margin = std::max(2.0f, depthSpan * 0.02f);
	return std::max(nearClip + 1.0f, maxDepth + margin);
}

bool intersectsViewDepthRange(const BoundingBox& bbox, const glm::mat4& viewMatrix, float rangeNear, float rangeFar)
{
	float minDepth = 0.0f;
	float maxDepth = 0.0f;
	if (!computeViewDepthRange(bbox, viewMatrix, minDepth, maxDepth)) return false;
	return !(maxDepth < rangeNear || minDepth > rangeFar);
}

bool buildCascadeProjectionFromCamera(
	const glm::mat4& cameraProjection,
	float cascadeNear,
	float cascadeFar,
	glm::mat4& outProjection)
{
	const float p00 = std::abs(cameraProjection[0][0]);
	const float p11 = std::abs(cameraProjection[1][1]);
	if (p00 <= 1e-6f || p11 <= 1e-6f) return false;

	const float aspect = p11 / p00;
	const float fovY = 2.0f * std::atan(1.0f / p11);
	outProjection = glm::perspective(fovY, aspect, cascadeNear, cascadeFar);
	if (cameraProjection[1][1] < 0.0f) outProjection[1][1] *= -1.0f;
	return true;
}

bool intersectBoundingBoxes(const BoundingBox& a, const BoundingBox& b, BoundingBox& outBBox)
{
	if (!a || !b) return false;
	outBBox.min = glm::max(a.min, b.min);
	outBBox.max = glm::min(a.max, b.max);
	return outBBox.isValid();
}

bool clipAABBByCascadeFrustumFast(const vks::Frustum& cascadeFrustum, const BoundingBox& objectBox, std::array<glm::vec3, 8>& outCorners)
{
	if (!objectBox) return false;
	if (!cascadeFrustum.checkAABB(objectBox.min, objectBox.max)) return false;

	std::array<glm::vec3, 8> frustumCorners{};
	if (!cascadeFrustum.getCorners(frustumCorners)) {
		outCorners = objectBox.corners();
		return true;
	}

	BoundingBox frustumBBox;
	for (const auto& p : frustumCorners) {
		frustumBBox.merge(p);
	}

	BoundingBox clippedBBox;
	if (!intersectBoundingBoxes(objectBox, frustumBBox, clippedBBox)) return false;
	outCorners = clippedBBox.corners();
	return true;
}
}

bool ShadowPassResources::createDepthImage(VkDevice device, vks::VulkanDevice* vulkanDevice, VkFormat depthFormat)
{
	assert(device);
	assert(vulkanDevice);

	VkImageCreateInfo imageInfo = vks::initializers::imageCreateInfo();
	imageInfo.imageType = VK_IMAGE_TYPE_2D;
	imageInfo.format = depthFormat;
	imageInfo.extent = { mapSize, mapSize, 1 };
	imageInfo.mipLevels = 1;
	imageInfo.arrayLayers = SHADOW_CASCADE_MAX;
	imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
	imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
	imageInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
	imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	VK_CHECK_RESULT(vkCreateImage(device, &imageInfo, nullptr, &depthImage));

	VkMemoryRequirements memReqs{};
	vkGetImageMemoryRequirements(device, depthImage, &memReqs);
	VkMemoryAllocateInfo memAlloc = vks::initializers::memoryAllocateInfo();
	memAlloc.allocationSize = memReqs.size;
	memAlloc.memoryTypeIndex = vulkanDevice->getMemoryType(memReqs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	VK_CHECK_RESULT(vkAllocateMemory(device, &memAlloc, nullptr, &depthMemory));
	VK_CHECK_RESULT(vkBindImageMemory(device, depthImage, depthMemory, 0));
	return true;
}

bool ShadowPassResources::createDepthImageViews(VkDevice device, VkFormat depthFormat)
{
	assert(device);
	assert(depthImage);

	VkImageViewCreateInfo viewInfo = vks::initializers::imageViewCreateInfo();
	viewInfo.image = depthImage;
	viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
	viewInfo.format = depthFormat;
	viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
	viewInfo.subresourceRange.baseMipLevel = 0;
	viewInfo.subresourceRange.levelCount = 1;
	viewInfo.subresourceRange.baseArrayLayer = 0;
	viewInfo.subresourceRange.layerCount = SHADOW_CASCADE_MAX;
	VK_CHECK_RESULT(vkCreateImageView(device, &viewInfo, nullptr, &depthArrayView));

	for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
		viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
		viewInfo.subresourceRange.baseArrayLayer = i;
		viewInfo.subresourceRange.layerCount = 1;
		VK_CHECK_RESULT(vkCreateImageView(device, &viewInfo, nullptr, &depthLayerViews[i]));
	}
	return true;
}

bool ShadowPassResources::createMomentsImage(VkDevice device, vks::VulkanDevice* vulkanDevice)
{
	assert(device);
	assert(vulkanDevice);

	VkImageCreateInfo imageInfo = vks::initializers::imageCreateInfo();
	imageInfo.imageType = VK_IMAGE_TYPE_2D;
	imageInfo.format = momentsFormat;
	imageInfo.extent = { mapSize, mapSize, 1 };
	imageInfo.mipLevels = 1;
	imageInfo.arrayLayers = SHADOW_CASCADE_MAX;
	imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
	imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
	imageInfo.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
	imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	VK_CHECK_RESULT(vkCreateImage(device, &imageInfo, nullptr, &momentsImage));

	VkMemoryRequirements memReqs{};
	vkGetImageMemoryRequirements(device, momentsImage, &memReqs);
	VkMemoryAllocateInfo memAlloc = vks::initializers::memoryAllocateInfo();
	memAlloc.allocationSize = memReqs.size;
	memAlloc.memoryTypeIndex = vulkanDevice->getMemoryType(memReqs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	VK_CHECK_RESULT(vkAllocateMemory(device, &memAlloc, nullptr, &momentsMemory));
	VK_CHECK_RESULT(vkBindImageMemory(device, momentsImage, momentsMemory, 0));
	return true;
}

bool ShadowPassResources::createMomentsImageViews(VkDevice device)
{
	assert(device);
	assert(momentsImage);

	VkImageViewCreateInfo viewInfo = vks::initializers::imageViewCreateInfo();
	viewInfo.image = momentsImage;
	viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
	viewInfo.format = momentsFormat;
	viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	viewInfo.subresourceRange.baseMipLevel = 0;
	viewInfo.subresourceRange.levelCount = 1;
	viewInfo.subresourceRange.baseArrayLayer = 0;
	viewInfo.subresourceRange.layerCount = SHADOW_CASCADE_MAX;
	VK_CHECK_RESULT(vkCreateImageView(device, &viewInfo, nullptr, &momentsArrayView));

	for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
		viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
		viewInfo.subresourceRange.baseArrayLayer = i;
		viewInfo.subresourceRange.layerCount = 1;
		VK_CHECK_RESULT(vkCreateImageView(device, &viewInfo, nullptr, &momentsLayerViews[i]));
	}
	return true;
}

bool ShadowPassResources::createMomentsBlurImage(VkDevice device, vks::VulkanDevice* vulkanDevice)
{
	assert(device);
	assert(vulkanDevice);

	VkImageCreateInfo imageInfo = vks::initializers::imageCreateInfo();
	imageInfo.imageType = VK_IMAGE_TYPE_2D;
	imageInfo.format = momentsFormat;
	imageInfo.extent = { mapSize, mapSize, 1 };
	imageInfo.mipLevels = 1;
	imageInfo.arrayLayers = SHADOW_CASCADE_MAX;
	imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
	imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
	imageInfo.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
	imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	VK_CHECK_RESULT(vkCreateImage(device, &imageInfo, nullptr, &momentsBlurImage));

	VkMemoryRequirements memReqs{};
	vkGetImageMemoryRequirements(device, momentsBlurImage, &memReqs);
	VkMemoryAllocateInfo memAlloc = vks::initializers::memoryAllocateInfo();
	memAlloc.allocationSize = memReqs.size;
	memAlloc.memoryTypeIndex = vulkanDevice->getMemoryType(memReqs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	VK_CHECK_RESULT(vkAllocateMemory(device, &memAlloc, nullptr, &momentsBlurMemory));
	VK_CHECK_RESULT(vkBindImageMemory(device, momentsBlurImage, momentsBlurMemory, 0));
	return true;
}

bool ShadowPassResources::createMomentsBlurImageViews(VkDevice device)
{
	assert(device);
	assert(momentsBlurImage);

	VkImageViewCreateInfo viewInfo = vks::initializers::imageViewCreateInfo();
	viewInfo.image = momentsBlurImage;
	viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
	viewInfo.format = momentsFormat;
	viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	viewInfo.subresourceRange.baseMipLevel = 0;
	viewInfo.subresourceRange.levelCount = 1;
	viewInfo.subresourceRange.baseArrayLayer = 0;
	viewInfo.subresourceRange.layerCount = SHADOW_CASCADE_MAX;
	VK_CHECK_RESULT(vkCreateImageView(device, &viewInfo, nullptr, &momentsBlurArrayView));

	for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
		viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
		viewInfo.subresourceRange.baseArrayLayer = i;
		viewInfo.subresourceRange.layerCount = 1;
		VK_CHECK_RESULT(vkCreateImageView(device, &viewInfo, nullptr, &momentsBlurLayerViews[i]));
	}
	return true;
}

bool ShadowPassResources::createDepthSampler(VkDevice device)
{
	assert(device);

	VkSamplerCreateInfo samplerCI = vks::initializers::samplerCreateInfo();
	samplerCI.magFilter = VK_FILTER_LINEAR;
	samplerCI.minFilter = VK_FILTER_LINEAR;
	samplerCI.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
	// 级联边界处 PCF 核如果采到 border（白）会形成漏光白线，改为 clamp-to-edge 保持边缘连续性。
	samplerCI.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerCI.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerCI.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerCI.maxAnisotropy = 1.0f;
	samplerCI.compareEnable = VK_FALSE;
	samplerCI.minLod = 0.0f;
	samplerCI.maxLod = 1.0f;
	samplerCI.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
	VK_CHECK_RESULT(vkCreateSampler(device, &samplerCI, nullptr, &depthSampler));
	return true;
}

bool ShadowPassResources::createBlurSampler(VkDevice device)
{
	assert(device);

	VkSamplerCreateInfo samplerCI = vks::initializers::samplerCreateInfo();
	samplerCI.magFilter = VK_FILTER_LINEAR;
	samplerCI.minFilter = VK_FILTER_LINEAR;
	samplerCI.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
	samplerCI.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerCI.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerCI.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerCI.maxAnisotropy = 1.0f;
	samplerCI.compareEnable = VK_FALSE;
	samplerCI.minLod = 0.0f;
	samplerCI.maxLod = 1.0f;
	samplerCI.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
	VK_CHECK_RESULT(vkCreateSampler(device, &samplerCI, nullptr, &blurSampler));
	return true;
}

bool ShadowPassResources::createRenderPass(VkDevice device, VkFormat depthFormat)
{
	assert(device);

	auto createShadowRenderPass = [&](VkAttachmentLoadOp colorLoadOp, VkAttachmentLoadOp depthLoadOp, VkImageLayout initialColorLayout, VkImageLayout initialDepthLayout, VkRenderPass& outRenderPass) {
		std::array<VkAttachmentDescription, 2> attachments{};
		attachments[0].format = momentsFormat;
		attachments[0].samples = VK_SAMPLE_COUNT_1_BIT;
		attachments[0].loadOp = colorLoadOp;
		attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		attachments[0].initialLayout = initialColorLayout;
		attachments[0].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

		attachments[1].format = depthFormat;
		attachments[1].samples = VK_SAMPLE_COUNT_1_BIT;
		attachments[1].loadOp = depthLoadOp;
		attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		attachments[1].initialLayout = initialDepthLayout;
		attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;

		VkAttachmentReference colorRef{};
		colorRef.attachment = 0;
		colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

		VkAttachmentReference depthRef{};
		depthRef.attachment = 1;
		depthRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

		VkSubpassDescription subpass{};
		subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		subpass.colorAttachmentCount = 1;
		subpass.pColorAttachments = &colorRef;
		subpass.pDepthStencilAttachment = &depthRef;

		std::array<VkSubpassDependency, 2> dependencies{};
		dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
		dependencies[0].dstSubpass = 0;
		dependencies[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dependencies[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dependencies[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		dependencies[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		dependencies[0].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

		dependencies[1].srcSubpass = 0;
		dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
		dependencies[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dependencies[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
		dependencies[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		dependencies[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
		dependencies[1].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

		VkRenderPassCreateInfo renderPassInfo = vks::initializers::renderPassCreateInfo();
		renderPassInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
		renderPassInfo.pAttachments = attachments.data();
		renderPassInfo.subpassCount = 1;
		renderPassInfo.pSubpasses = &subpass;
		renderPassInfo.dependencyCount = static_cast<uint32_t>(dependencies.size());
		renderPassInfo.pDependencies = dependencies.data();
		VK_CHECK_RESULT(vkCreateRenderPass(device, &renderPassInfo, nullptr, &outRenderPass));
	};

	createShadowRenderPass(
		VK_ATTACHMENT_LOAD_OP_CLEAR,
		VK_ATTACHMENT_LOAD_OP_CLEAR,
		VK_IMAGE_LAYOUT_UNDEFINED,
		VK_IMAGE_LAYOUT_UNDEFINED,
		opaqueRenderPass);
	createShadowRenderPass(
		VK_ATTACHMENT_LOAD_OP_LOAD,
		VK_ATTACHMENT_LOAD_OP_LOAD,
		VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
		VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
		cutoutRenderPass);
	return true;
}

bool ShadowPassResources::createBlurRenderPass(VkDevice device)
{
	assert(device);

	VkAttachmentDescription attachment{};
	attachment.format = momentsFormat;
	attachment.samples = VK_SAMPLE_COUNT_1_BIT;
	attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
	attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
	attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
	attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	attachment.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

	VkAttachmentReference colorRef{};
	colorRef.attachment = 0;
	colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

	VkSubpassDescription subpass{};
	subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	subpass.colorAttachmentCount = 1;
	subpass.pColorAttachments = &colorRef;

	std::array<VkSubpassDependency, 2> dependencies{};
	dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
	dependencies[0].dstSubpass = 0;
	dependencies[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	dependencies[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	dependencies[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
	dependencies[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
	dependencies[0].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

	dependencies[1].srcSubpass = 0;
	dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
	dependencies[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	dependencies[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
	dependencies[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
	dependencies[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
	dependencies[1].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

	VkRenderPassCreateInfo renderPassInfo = vks::initializers::renderPassCreateInfo();
	renderPassInfo.attachmentCount = 1;
	renderPassInfo.pAttachments = &attachment;
	renderPassInfo.subpassCount = 1;
	renderPassInfo.pSubpasses = &subpass;
	renderPassInfo.dependencyCount = static_cast<uint32_t>(dependencies.size());
	renderPassInfo.pDependencies = dependencies.data();
	VK_CHECK_RESULT(vkCreateRenderPass(device, &renderPassInfo, nullptr, &blurRenderPass));
	return true;
}

bool ShadowPassResources::createFramebuffers(VkDevice device)
{
	assert(device);
	assert(opaqueRenderPass);

	for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
		std::array<VkImageView, 2> attachments = {
			momentsLayerViews[i],
			depthLayerViews[i]
		};
		VkFramebufferCreateInfo frameBufferCI = vks::initializers::framebufferCreateInfo();
		frameBufferCI.renderPass = opaqueRenderPass;
		frameBufferCI.attachmentCount = static_cast<uint32_t>(attachments.size());
		frameBufferCI.pAttachments = attachments.data();
		frameBufferCI.width = mapSize;
		frameBufferCI.height = mapSize;
		frameBufferCI.layers = 1;
		VK_CHECK_RESULT(vkCreateFramebuffer(device, &frameBufferCI, nullptr, &framebuffers[i]));
	}
	return true;
}

bool ShadowPassResources::createBlurFramebuffers(VkDevice device)
{
	assert(device);
	assert(blurRenderPass);

	for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
		{
			VkImageView attachments[1] = { momentsBlurLayerViews[i] };
			VkFramebufferCreateInfo frameBufferCI = vks::initializers::framebufferCreateInfo();
			frameBufferCI.renderPass = blurRenderPass;
			frameBufferCI.attachmentCount = 1;
			frameBufferCI.pAttachments = attachments;
			frameBufferCI.width = mapSize;
			frameBufferCI.height = mapSize;
			frameBufferCI.layers = 1;
			VK_CHECK_RESULT(vkCreateFramebuffer(device, &frameBufferCI, nullptr, &blurXFramebuffers[i]));
		}
		{
			VkImageView attachments[1] = { momentsLayerViews[i] };
			VkFramebufferCreateInfo frameBufferCI = vks::initializers::framebufferCreateInfo();
			frameBufferCI.renderPass = blurRenderPass;
			frameBufferCI.attachmentCount = 1;
			frameBufferCI.pAttachments = attachments;
			frameBufferCI.width = mapSize;
			frameBufferCI.height = mapSize;
			frameBufferCI.layers = 1;
			VK_CHECK_RESULT(vkCreateFramebuffer(device, &frameBufferCI, nullptr, &blurYFramebuffers[i]));
		}
	}
	return true;
}

bool ShadowPassResources::createCascadeCameraResources(
	VkDevice device,
	vks::VulkanDevice* vulkanDevice,
	VkDescriptorPool descriptorPoolIn,
	VkDescriptorSetLayout cameraDescriptorSetLayout)
{
	assert(device);
	assert(vulkanDevice);
	assert(descriptorPoolIn);
	assert(cameraDescriptorSetLayout);

	for (uint32_t frameIndex = 0; frameIndex < kMaxFramesInFlight; ++frameIndex) {
		for (uint32_t cascadeIndex = 0; cascadeIndex < SHADOW_CASCADE_MAX; ++cascadeIndex) {
			VkDescriptorSetAllocateInfo allocInfo = vks::initializers::descriptorSetAllocateInfo(descriptorPoolIn, &cameraDescriptorSetLayout, 1);
			VK_CHECK_RESULT(vkAllocateDescriptorSets(device, &allocInfo, &cameraDescriptorSets[frameIndex][cascadeIndex]));
			VK_CHECK_RESULT(vulkanDevice->createBuffer(
				VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
				VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
				&cameraUniformBuffers[frameIndex][cascadeIndex],
				sizeof(CameraUniforms)));

			VkWriteDescriptorSet write = vks::initializers::writeDescriptorSet(
				cameraDescriptorSets[frameIndex][cascadeIndex],
				VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
				CAMERA_BINDING,
				&cameraUniformBuffers[frameIndex][cascadeIndex].descriptor);
			vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
		}
	}
	return true;
}

bool ShadowPassResources::createBlurDescriptors(VkDevice device, VkDescriptorPool descriptorPoolIn)
{
	assert(device);
	assert(descriptorPoolIn);
	assert(blurSampler);

	std::vector<VkDescriptorSetLayoutBinding> bindings = {
		vks::initializers::descriptorSetLayoutBinding(
			VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
			VK_SHADER_STAGE_FRAGMENT_BIT,
			0)
	};
	VkDescriptorSetLayoutCreateInfo layoutCI = vks::initializers::descriptorSetLayoutCreateInfo(bindings.data(), static_cast<uint32_t>(bindings.size()));
	VK_CHECK_RESULT(vkCreateDescriptorSetLayout(device, &layoutCI, nullptr, &blurDescriptorSetLayout));

	for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
		VkDescriptorSetAllocateInfo allocInfo = vks::initializers::descriptorSetAllocateInfo(descriptorPoolIn, &blurDescriptorSetLayout, 1);
		VK_CHECK_RESULT(vkAllocateDescriptorSets(device, &allocInfo, &blurXDescriptorSets[i]));
		VK_CHECK_RESULT(vkAllocateDescriptorSets(device, &allocInfo, &blurYDescriptorSets[i]));

		VkDescriptorImageInfo srcMoments{};
		srcMoments.sampler = blurSampler;
		srcMoments.imageView = momentsLayerViews[i];
		srcMoments.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		VkWriteDescriptorSet writeX = vks::initializers::writeDescriptorSet(
			blurXDescriptorSets[i],
			VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
			0,
			&srcMoments);
		vkUpdateDescriptorSets(device, 1, &writeX, 0, nullptr);

		VkDescriptorImageInfo srcBlur{};
		srcBlur.sampler = blurSampler;
		srcBlur.imageView = momentsBlurLayerViews[i];
		srcBlur.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		VkWriteDescriptorSet writeY = vks::initializers::writeDescriptorSet(
			blurYDescriptorSets[i],
			VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
			0,
			&srcBlur);
		vkUpdateDescriptorSets(device, 1, &writeY, 0, nullptr);
	}
	return true;
}

bool ShadowPassResources::createPipelineLayout(VkDevice device, const std::array<VkDescriptorSetLayout, SET_COUNT>& descriptorSetLayouts)
{
	assert(device);

	VkPipelineLayoutCreateInfo pipelineLayoutCI = vks::initializers::pipelineLayoutCreateInfo(descriptorSetLayouts.data(), descriptorSetLayouts.size());
	std::vector<VkPushConstantRange> pushConstantRanges = {
		vks::initializers::pushConstantRange(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(PushConsts), 0),
	};
	pipelineLayoutCI.pushConstantRangeCount = static_cast<uint32_t>(pushConstantRanges.size());
	pipelineLayoutCI.pPushConstantRanges = pushConstantRanges.data();
	VK_CHECK_RESULT(vkCreatePipelineLayout(device, &pipelineLayoutCI, nullptr, &pipelineLayout));
	return true;
}

bool ShadowPassResources::createPipeline(
	VkDevice device,
	VkPipelineCache pipelineCache,
	GLTFShaderManager* shaderMgr,
	AnimatedModel* model,
	const ShaderMacros& shaderMacros,
	const ConstantValue& constantValue)
{
	assert(device);
	assert(pipelineLayout);
	assert(opaqueRenderPass);
	assert(cutoutRenderPass);
	assert(shaderMgr);
	assert(model);

	VkPipelineVertexInputStateCreateInfo vertexInputStateCI = vks::initializers::pipelineVertexInputStateCreateInfo();
	const std::vector<VkVertexInputBindingDescription> vertexInputBindings = {
		vks::initializers::vertexInputBindingDescription(0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX),
	};
	auto vertexAttributes = model->getVertexAttributesDesc();
	vertexInputStateCI.vertexBindingDescriptionCount = static_cast<uint32_t>(vertexInputBindings.size());
	vertexInputStateCI.pVertexBindingDescriptions = vertexInputBindings.data();
	vertexInputStateCI.vertexAttributeDescriptionCount = static_cast<uint32_t>(vertexAttributes.size());
	vertexInputStateCI.pVertexAttributeDescriptions = vertexAttributes.data();

	VkPipelineInputAssemblyStateCreateInfo inputAssemblyStateCI = vks::initializers::pipelineInputAssemblyStateCreateInfo(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, 0, VK_FALSE);
	VkPipelineRasterizationStateCreateInfo rasterizationStateCI = vks::initializers::pipelineRasterizationStateCreateInfo(
		VK_POLYGON_MODE_FILL, VK_CULL_MODE_BACK_BIT, VK_FRONT_FACE_COUNTER_CLOCKWISE, 0);
	VkPipelineDepthStencilStateCreateInfo depthStencilStateCI = vks::initializers::pipelineDepthStencilStateCreateInfo(
		VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS_OR_EQUAL);
	VkPipelineViewportStateCreateInfo viewportStateCI = vks::initializers::pipelineViewportStateCreateInfo(1, 1, 0);
	VkPipelineMultisampleStateCreateInfo multisampleStateCI = vks::initializers::pipelineMultisampleStateCreateInfo(VK_SAMPLE_COUNT_1_BIT, 0);
	const std::vector<VkDynamicState> dynamicStateEnables = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
	VkPipelineDynamicStateCreateInfo dynamicStateCI = vks::initializers::pipelineDynamicStateCreateInfo(
		dynamicStateEnables.data(), static_cast<uint32_t>(dynamicStateEnables.size()), 0);
	VkPipelineColorBlendAttachmentState colorBlendAttachment = vks::initializers::pipelineColorBlendAttachmentState(
		0xf, VK_FALSE);
	VkPipelineColorBlendStateCreateInfo colorBlendStateCI = vks::initializers::pipelineColorBlendStateCreateInfo(1, &colorBlendAttachment);

	std::vector<VkSpecializationMapEntry> constantEntries;
	constantEntries.reserve(ConstantValue::kCount);
	for (size_t constantId = 0; constantId < ConstantValue::kCount; ++constantId) {
		constantEntries.push_back(vks::initializers::specializationMapEntry(
			static_cast<uint32_t>(constantId),
			static_cast<uint32_t>(sizeof(int) * constantId),
			sizeof(int)));
	}
	VkSpecializationInfo specInfo = vks::initializers::specializationInfo(constantEntries, constantValue.byteSize(), constantValue.data());

	VkGraphicsPipelineCreateInfo pipelineCI = vks::initializers::pipelineCreateInfo(pipelineLayout, opaqueRenderPass, 0);
	pipelineCI.pVertexInputState = &vertexInputStateCI;
	pipelineCI.pInputAssemblyState = &inputAssemblyStateCI;
	pipelineCI.pRasterizationState = &rasterizationStateCI;
	pipelineCI.pColorBlendState = &colorBlendStateCI;
	pipelineCI.pMultisampleState = &multisampleStateCI;
	pipelineCI.pViewportState = &viewportStateCI;
	pipelineCI.pDepthStencilState = &depthStencilStateCI;
	pipelineCI.pDynamicState = &dynamicStateCI;

	auto createShadowPipeline = [&](VkRenderPass renderPass, const char* vertName, const char* fragName, VkPipeline& outPipeline) -> bool {
		std::array<VkPipelineShaderStageCreateInfo, 2> shaderStages = {
			shaderMgr->loadShaderStage(vertName, shaderMacros),
			shaderMgr->loadShaderStage(fragName, shaderMacros)
		};
		shaderStages[0].pSpecializationInfo = &specInfo;
		shaderStages[1].pSpecializationInfo = &specInfo;
		pipelineCI.renderPass = renderPass;
		pipelineCI.stageCount = static_cast<uint32_t>(shaderStages.size());
		pipelineCI.pStages = shaderStages.data();
		return vkCreateGraphicsPipelines(device, pipelineCache, 1, &pipelineCI, nullptr, &outPipeline) == VK_SUCCESS;
	};

	if (!createShadowPipeline(opaqueRenderPass, "shadow_caster.vert", "shadow_caster.frag", pipeline)) return false;
	if (!createShadowPipeline(cutoutRenderPass, "shadow_cutout.vert", "shadow_cutout.frag", cutoutPipeline)) return false;
	return true;
}

bool ShadowPassResources::createBlurPipeline(
	VkDevice device,
	VkPipelineCache pipelineCache,
	GLTFShaderManager* shaderMgr,
	const ShaderMacros& shaderMacros)
{
	assert(device);
	assert(blurRenderPass);
	assert(blurDescriptorSetLayout);
	assert(shaderMgr);

	VkPipelineLayoutCreateInfo pipelineLayoutCI = vks::initializers::pipelineLayoutCreateInfo(&blurDescriptorSetLayout, 1);
	VkPushConstantRange pushRange = vks::initializers::pushConstantRange(VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(ShadowBlurPushConst), 0);
	pipelineLayoutCI.pushConstantRangeCount = 1;
	pipelineLayoutCI.pPushConstantRanges = &pushRange;
	VK_CHECK_RESULT(vkCreatePipelineLayout(device, &pipelineLayoutCI, nullptr, &blurPipelineLayout));

	VkPipelineVertexInputStateCreateInfo vertexInputStateCI = vks::initializers::pipelineVertexInputStateCreateInfo();
	VkPipelineInputAssemblyStateCreateInfo inputAssemblyStateCI = vks::initializers::pipelineInputAssemblyStateCreateInfo(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, 0, VK_FALSE);
	VkPipelineRasterizationStateCreateInfo rasterizationStateCI = vks::initializers::pipelineRasterizationStateCreateInfo(
		VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE, VK_FRONT_FACE_COUNTER_CLOCKWISE, 0);
	VkPipelineDepthStencilStateCreateInfo depthStencilStateCI = vks::initializers::pipelineDepthStencilStateCreateInfo(
		VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS);
	VkPipelineViewportStateCreateInfo viewportStateCI = vks::initializers::pipelineViewportStateCreateInfo(1, 1, 0);
	VkPipelineMultisampleStateCreateInfo multisampleStateCI = vks::initializers::pipelineMultisampleStateCreateInfo(VK_SAMPLE_COUNT_1_BIT, 0);
	const std::vector<VkDynamicState> dynamicStateEnables = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
	VkPipelineDynamicStateCreateInfo dynamicStateCI = vks::initializers::pipelineDynamicStateCreateInfo(
		dynamicStateEnables.data(), static_cast<uint32_t>(dynamicStateEnables.size()), 0);
	VkPipelineColorBlendAttachmentState colorBlendAttachment = vks::initializers::pipelineColorBlendAttachmentState(0xf, VK_FALSE);
	VkPipelineColorBlendStateCreateInfo colorBlendStateCI = vks::initializers::pipelineColorBlendStateCreateInfo(1, &colorBlendAttachment);

	std::array<VkPipelineShaderStageCreateInfo, 2> shaderStages = {
		shaderMgr->loadShaderStage("shadow_blur.vert", shaderMacros),
		shaderMgr->loadShaderStage("shadow_blur.frag", shaderMacros)
	};
	VkSpecializationMapEntry axisSpecEntry = vks::initializers::specializationMapEntry(0, 0, sizeof(int));
	int axisX = 0;
	int axisY = 1;
	VkSpecializationInfo specX = vks::initializers::specializationInfo(1, &axisSpecEntry, sizeof(int), &axisX);
	VkSpecializationInfo specY = vks::initializers::specializationInfo(1, &axisSpecEntry, sizeof(int), &axisY);

	VkGraphicsPipelineCreateInfo pipelineCI = vks::initializers::pipelineCreateInfo(blurPipelineLayout, blurRenderPass, 0);
	pipelineCI.pVertexInputState = &vertexInputStateCI;
	pipelineCI.pInputAssemblyState = &inputAssemblyStateCI;
	pipelineCI.pRasterizationState = &rasterizationStateCI;
	pipelineCI.pColorBlendState = &colorBlendStateCI;
	pipelineCI.pMultisampleState = &multisampleStateCI;
	pipelineCI.pViewportState = &viewportStateCI;
	pipelineCI.pDepthStencilState = &depthStencilStateCI;
	pipelineCI.pDynamicState = &dynamicStateCI;
	pipelineCI.stageCount = static_cast<uint32_t>(shaderStages.size());
	pipelineCI.pStages = shaderStages.data();

	shaderStages[1].pSpecializationInfo = &specX;
	VK_CHECK_RESULT(vkCreateGraphicsPipelines(device, pipelineCache, 1, &pipelineCI, nullptr, &blurXPipeline));
	shaderStages[1].pSpecializationInfo = &specY;
	VK_CHECK_RESULT(vkCreateGraphicsPipelines(device, pipelineCache, 1, &pipelineCI, nullptr, &blurYPipeline));
	return true;
}

void ShadowPassResources::applyDebugLabels(GLTFDebugLabelHelper* debugLabel) const
{
	if (!debugLabel) return;

	debugLabel->setRenderPass(opaqueRenderPass, "ShadowPass.Opaque.RenderPass");
	debugLabel->setRenderPass(cutoutRenderPass, "ShadowPass.Cutout.RenderPass");
	debugLabel->setImage(depthImage, "ShadowPass.Depth.Image");
	debugLabel->setImageView(depthArrayView, "ShadowPass.Depth.ArrayView");
	debugLabel->setImage(momentsImage, "ShadowPass.Moments.Image");
	debugLabel->setImageView(momentsArrayView, "ShadowPass.Moments.ArrayView");
	debugLabel->setImage(momentsBlurImage, "ShadowPass.MomentsBlur.Image");
	debugLabel->setImageView(momentsBlurArrayView, "ShadowPass.MomentsBlur.ArrayView");
	debugLabel->setSampler(depthSampler, "ShadowPass.Depth.Sampler");
	debugLabel->setSampler(blurSampler, "ShadowPass.Blur.Sampler");
	for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
		debugLabel->setImageView(depthLayerViews[i], "ShadowPass.Depth.LayerView." + std::to_string(i));
		debugLabel->setImageView(momentsLayerViews[i], "ShadowPass.Moments.LayerView." + std::to_string(i));
		debugLabel->setImageView(momentsBlurLayerViews[i], "ShadowPass.MomentsBlur.LayerView." + std::to_string(i));
		debugLabel->setFramebuffer(framebuffers[i], "ShadowPass.Framebuffer." + std::to_string(i));
		debugLabel->setFramebuffer(blurXFramebuffers[i], "ShadowPass.BlurX.Framebuffer." + std::to_string(i));
		debugLabel->setFramebuffer(blurYFramebuffers[i], "ShadowPass.BlurY.Framebuffer." + std::to_string(i));
		for (uint32_t frameIndex = 0; frameIndex < kMaxFramesInFlight; ++frameIndex) {
			debugLabel->setBuffer(
				cameraUniformBuffers[frameIndex][i].buffer,
				"ShadowPass.Camera.Frame." + std::to_string(frameIndex) + ".Cascade." + std::to_string(i) + ".UBO");
		}
	}
	debugLabel->setPipelineLayout(pipelineLayout, "ShadowPass.PipelineLayout");
	debugLabel->setPipeline(pipeline, "ShadowPass.Pipeline");
	debugLabel->setPipeline(cutoutPipeline, "ShadowPass.Cutout.Pipeline");
	debugLabel->setRenderPass(blurRenderPass, "ShadowPass.Blur.RenderPass");
	debugLabel->setPipelineLayout(blurPipelineLayout, "ShadowPass.Blur.PipelineLayout");
	debugLabel->setPipeline(blurXPipeline, "ShadowPass.BlurX.Pipeline");
	debugLabel->setPipeline(blurYPipeline, "ShadowPass.BlurY.Pipeline");
}

void ShadowPassResources::destroy(VkDevice device, VkDescriptorPool descriptorPoolIn)
{
	for (auto& frameDescriptorSets : cameraDescriptorSets) {
		for (auto& ds : frameDescriptorSets) {
			vkSafeFreeDescriptorSets(device, descriptorPoolIn, 1, ds);
		}
	}
	for (auto& ds : blurXDescriptorSets) {
		vkSafeFreeDescriptorSets(device, descriptorPoolIn, 1, ds);
	}
	for (auto& ds : blurYDescriptorSets) {
		vkSafeFreeDescriptorSets(device, descriptorPoolIn, 1, ds);
	}
	for (auto& frameUbos : cameraUniformBuffers) {
		for (auto& cameraUbo : frameUbos) {
			cameraUbo.destroy();
		}
	}
	for (auto& fb : framebuffers) {
		vkSafeDestroyFramebuffer(device, fb);
	}
	for (auto& fb : blurXFramebuffers) {
		vkSafeDestroyFramebuffer(device, fb);
	}
	for (auto& fb : blurYFramebuffers) {
		vkSafeDestroyFramebuffer(device, fb);
	}

	vkSafeDestroyPipeline(device, blurXPipeline);
	vkSafeDestroyPipeline(device, blurYPipeline);
	vkSafeDestroyPipelineLayout(device, blurPipelineLayout);
	vkSafeDestroyRenderPass(device, blurRenderPass);
	vkSafeDestroyDescriptorSetLayout(device, blurDescriptorSetLayout);
	vkSafeDestroySampler(device, blurSampler);
	vkSafeDestroyPipeline(device, pipeline);
	vkSafeDestroyPipeline(device, cutoutPipeline);
	vkSafeDestroyPipelineLayout(device, pipelineLayout);
	vkSafeDestroyRenderPass(device, opaqueRenderPass);
	vkSafeDestroyRenderPass(device, cutoutRenderPass);
	vkSafeDestroySampler(device, depthSampler);
	for (auto& view : depthLayerViews) {
		vkSafeDestroyImageView(device, view);
	}
	vkSafeDestroyImageView(device, depthArrayView);
	vkSafeDestroyImage(device, depthImage);
	vkSafeFreeMemory(device, depthMemory);
	for (auto& view : momentsLayerViews) {
		vkSafeDestroyImageView(device, view);
	}
	vkSafeDestroyImageView(device, momentsArrayView);
	vkSafeDestroyImage(device, momentsImage);
	vkSafeFreeMemory(device, momentsMemory);
	for (auto& view : momentsBlurLayerViews) {
		vkSafeDestroyImageView(device, view);
	}
	vkSafeDestroyImageView(device, momentsBlurArrayView);
	vkSafeDestroyImage(device, momentsBlurImage);
	vkSafeFreeMemory(device, momentsBlurMemory);

	descriptorPool = VK_NULL_HANDLE;
	for (auto& v : zHysteresisValidByCascade) v = false;
	for (auto& v : zNearDepthByCascade) v = 0.0f;
	for (auto& v : zFarDepthByCascade) v = 0.0f;
	for (auto& v : cascadeCameraParams) v = {};
}

bool VulkanGLTFSampleViewer::createShadowPassResources()
{
	shadowPass_.destroy(device, descriptorPool);
	shadowMapDescriptorView_ = VK_NULL_HANDLE;
	shadowMapDescriptorSampler_ = VK_NULL_HANDLE;
	shadowMapDescriptorLayout_ = VK_IMAGE_LAYOUT_UNDEFINED;
	shadowPass_.descriptorPool = descriptorPool;
	if (!model_ || !cameraFac_ || !mtlFac_ || !enviroment_ || !lightMgr_ || !shaderMgr_) return false;

	shadowPass_.cascadeCount = std::clamp(shadowPass_.cascadeCount, 1u, uint32_t(SHADOW_CASCADE_MAX));
	SAFE_ASSERT(shadowPass_.createDepthImage(device, vulkanDevice, depthFormat));
	SAFE_ASSERT(shadowPass_.createDepthImageViews(device, depthFormat));
	SAFE_ASSERT(shadowPass_.createMomentsImage(device, vulkanDevice));
	SAFE_ASSERT(shadowPass_.createMomentsImageViews(device));
	SAFE_ASSERT(shadowPass_.createMomentsBlurImage(device, vulkanDevice));
	SAFE_ASSERT(shadowPass_.createMomentsBlurImageViews(device));
	SAFE_ASSERT(shadowPass_.createDepthSampler(device));
	SAFE_ASSERT(shadowPass_.createBlurSampler(device));
	SAFE_ASSERT(shadowPass_.createRenderPass(device, depthFormat));
	SAFE_ASSERT(shadowPass_.createBlurRenderPass(device));
	SAFE_ASSERT(shadowPass_.createFramebuffers(device));
	SAFE_ASSERT(shadowPass_.createBlurFramebuffers(device));
	SAFE_ASSERT(shadowPass_.createBlurDescriptors(device, descriptorPool));

	SAFE_ASSERT(syncShadowMapDescriptorForCurrentMode());

	SAFE_ASSERT(shadowPass_.createCascadeCameraResources(device, vulkanDevice, descriptorPool, cameraFac_->descriptorSetLayout));

	std::array<VkDescriptorSetLayout, SET_COUNT> descriptorSetLayouts = {
		enviroment_->descriptorSetLayout,
		cameraFac_->descriptorSetLayout,
		lightMgr_->descriptorSetLayout,
		mtlFac_->getDescriptorSetLayout()
	};
	SAFE_ASSERT(shadowPass_.createPipelineLayout(device, descriptorSetLayouts));
	SAFE_ASSERT(shadowPass_.createPipeline(device, pipelineCache, shaderMgr_.get(), model_.get(), modelShaderMacros_, constantValue_));
	SAFE_ASSERT(shadowPass_.createBlurPipeline(device, pipelineCache, shaderMgr_.get(), modelShaderMacros_));
	shadowPass_.applyDebugLabels(debugLabel_.get());

	updateShadowCamera();
	return true;
}

void VulkanGLTFSampleViewer::updateShadowCamera()
{
	if (!lightMgr_ || !userCamera_) return;

	const uint32_t cascadeCount = std::clamp(shadowPass_.cascadeCount, 1u, uint32_t(SHADOW_CASCADE_MAX));
	shadowPass_.cascadeCount = cascadeCount;
	for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
		lightMgr_->params.u_ShadowViewProjection[i] = glm::mat4(1.0f);
	}

	float nearClip = std::max(0.01f, userCamera_->getNearClip());
	const glm::mat4 viewMatrix = userCamera_->getViewMatrix();
	
	const float manualShadowDistanceCap = std::max(nearClip + 1.0f, shadowPass_.maxDistance);
	float shadowDistanceLimit = manualShadowDistanceCap;
	shadowMaxDistanceAutoValue_ = manualShadowDistanceCap;
	if (shadowMaxDistanceAuto_) {
		shadowMaxDistanceAutoValue_ = estimateShadowMaxDistanceFromSceneBounds(getSceneBoundingBox(), viewMatrix, nearClip, manualShadowDistanceCap);
		shadowDistanceLimit = std::clamp(shadowMaxDistanceAutoValue_, nearClip + 1.0f, manualShadowDistanceCap);
	}

	float farClip = userCamera_->getFarClip();
	farClip = std::max(nearClip + 0.01f, std::min(farClip, std::max(nearClip + 1.0f, shadowDistanceLimit)));

	glm::vec3 lightDir = glm::normalize(glm::vec3(-0.6f, -1.0f, -0.2f));
	for (int i = 0; i < lightMgr_->params.u_LightCount; ++i) {
		const auto& light = lightMgr_->params.u_Lights[i];
		if (light.type == LightType_Directional) {
			lightDir = glm::normalize(light.direction);
			break;
		}
	}
	if (glm::length(lightDir) < 1e-5f) lightDir = glm::normalize(glm::vec3(-0.6f, -1.0f, -0.2f));

	std::vector<BoundingBox> visibleObjectBoxes;
	const glm::mat4 cameraViewProjection = userCamera_->getViewProjectionMatrix();
	vks::Frustum cameraFrustum(cameraViewProjection);
	for (const auto& modelHandle : sceneModels_) {
		if (!modelHandle) continue;
	#if 0
		const BoundingBox worldBBox = modelHandle->getWorldBBox().transform(modelHandle->rootTransform_);
		if (worldBBox && cameraFrustum.checkAABB(worldBBox.min, worldBBox.max)) {
			visibleObjectBoxes.push_back(worldBBox);
		}
	#else
		modelHandle->appendVisibleNodeWorldBBoxes(cameraViewProjection, visibleObjectBoxes);
	#endif
	}
	if (visibleObjectBoxes.empty()) return;

	const glm::mat4 cameraProjection = userCamera_->getProjectionMatrix();

	std::array<float, SHADOW_CASCADE_MAX> cascadeSplits = {};
	auto buildShadowCascades = [&]() 
	{
		float effectiveNear = std::numeric_limits<float>::max();
		float effectiveFar = -std::numeric_limits<float>::max();
		for (const auto& box : visibleObjectBoxes) {
			float boxMinDepth = 0.0f;
			float boxMaxDepth = 0.0f;
			if (computeViewDepthRange(box, viewMatrix, boxMinDepth, boxMaxDepth)) {
				if (boxMinDepth < boxMaxDepth && boxMinDepth < farClip && boxMaxDepth > nearClip) {
					effectiveNear = std::min(effectiveNear, boxMinDepth);
					effectiveFar = std::max(effectiveFar, boxMaxDepth);
				}
			}
		}
		effectiveNear = std::max(effectiveNear, nearClip);
		effectiveFar = std::min(effectiveFar, farClip);
		if (effectiveNear >= effectiveFar) {
			effectiveNear = nearClip;
			effectiveFar = farClip;
		}

		const float effectiveSpan = std::max(0.01f, effectiveFar - effectiveNear);
		const float effectiveMargin = std::max(0.25f, effectiveSpan * 0.05f);
		const float extendedNear = std::max(nearClip, effectiveNear - effectiveMargin);
		const float extendedFar = std::min(farClip, effectiveFar + effectiveMargin);
		if (extendedNear < extendedFar - 0.01f) {
			effectiveNear = extendedNear;
			effectiveFar = extendedFar;
		}

		buildCascadeSplits(effectiveNear, effectiveFar, cascadeCount, shadowPass_.splitLambda, cascadeSplits);
		lightMgr_->params.u_ShadowCascadeCount = static_cast<int>(cascadeCount);
		// 级联边界过渡带比例，供 shader 在 split 附近平滑拼接，降低可见接缝。
		lightMgr_->params.u_ShadowCascadeBlend = (cascadeCount > 1) ? 0.10f : 0.0f;
		lightMgr_->params.u_ShadowMaxDistance = effectiveFar;
		lightMgr_->params.u_ShadowSplitLambda = shadowPass_.splitLambda;
		lightMgr_->params.u_ShadowCascadeSplits = glm::vec4(effectiveFar);
		for (uint32_t i = 0; i < cascadeCount; ++i) {
			lightMgr_->params.u_ShadowCascadeSplits[i] = cascadeSplits[i];
		}
		return effectiveNear;
	};
	float effectiveNear = buildShadowCascades();

	const glm::vec3 upRef = (std::abs(glm::dot(lightDir, glm::vec3(0.0f, 1.0f, 0.0f))) > 0.99f)
		? glm::vec3(1.0f, 0.0f, 0.0f)
		: glm::vec3(0.0f, 1.0f, 0.0f);
	std::array<bool, SHADOW_CASCADE_MAX> cascadeHasValidFit{};
	for (uint32_t cascadeIndex = 0; cascadeIndex < cascadeCount; ++cascadeIndex) {
		const float cascadeNearBase = (cascadeIndex == 0) ? effectiveNear : cascadeSplits[cascadeIndex - 1];
		const float cascadeFarBase = cascadeSplits[cascadeIndex];
		const float cascadeSpan = std::max(0.01f, cascadeFarBase - cascadeNearBase);
		// 在 split 两侧引入重叠区，避免相邻 cascade 由于紧裁剪产生“刚好漏一条线”的空隙。
		const float depthOverlap = (cascadeCount > 1) ? std::max(0.25f, cascadeSpan * 0.10f) : 0.0f;
		const float cascadeNear = std::max(effectiveNear, cascadeNearBase - depthOverlap);
		const float cascadeFar = std::min(farClip, cascadeFarBase + depthOverlap);
		glm::mat4 cascadeProjection{};
		if (!buildCascadeProjectionFromCamera(cameraProjection, cascadeNear, cascadeFar, cascadeProjection)) continue;
		vks::Frustum cascadeFrustum(cascadeProjection * viewMatrix);

		std::vector<glm::vec3> receiverPoints;
		receiverPoints.reserve(visibleObjectBoxes.size() * 8);
	#if GLTF_SHADOW_CASCADE_CLIP_MODE == GLTF_SHADOW_CASCADE_CLIP_MODE_PRECISE
		std::vector<glm::vec3> clippedPoints;
		clippedPoints.reserve(64);
		for (const auto& box : visibleObjectBoxes) {
			if (!intersectsViewDepthRange(box, viewMatrix, cascadeNear, cascadeFar)) continue;
			clippedPoints.clear();
			if (!cascadeFrustum.clipAABB(box.min, box.max, clippedPoints)) continue;
			receiverPoints.insert(receiverPoints.end(), clippedPoints.begin(), clippedPoints.end());
		}
	#else
		std::array<glm::vec3, 8> clippedCorners{};
		for (const auto& box : visibleObjectBoxes) {
			if (!intersectsViewDepthRange(box, viewMatrix, cascadeNear, cascadeFar)) continue;
			if (!clipAABBByCascadeFrustumFast(cascadeFrustum, box, clippedCorners)) continue;
			receiverPoints.insert(receiverPoints.end(), clippedCorners.begin(), clippedCorners.end());
		}
	#endif
		if (receiverPoints.empty()) continue;

		BoundingBox receiverBBox;
		for (const auto& p : receiverPoints) {
			receiverBBox.merge(p);
		}
		const glm::vec3 receiverCenter = receiverBBox.center();
		
		float receiverRadius = 0.0f;
		for (const auto& p : receiverPoints) {
			receiverRadius = std::max(receiverRadius, glm::length(p - receiverCenter));
		}
		receiverRadius = std::max(receiverRadius, 1.0f);

		glm::vec3 eye = receiverCenter - lightDir * (receiverRadius * 2.0f + 1.0f);
		glm::mat4 lightView = glm::lookAt(eye, receiverCenter, upRef);

		glm::vec3 lsMin(std::numeric_limits<float>::max());
		glm::vec3 lsMax(-std::numeric_limits<float>::max());
		for (const auto& point : receiverPoints) {
			const glm::vec3 p = glm::vec3(lightView * glm::vec4(point, 1.0f));
			lsMin = glm::min(lsMin, p);
			lsMax = glm::max(lsMax, p);
		}

		const float candidateNearDepth = std::max(0.0f, -lsMax.z);
		const float candidateReceiverFarDepth = std::max(candidateNearDepth + 0.001f, -lsMin.z);
		const float casterExtrusion = std::max(2.0f, cascadeFar - cascadeNear);
		const float candidateFarDepth = candidateReceiverFarDepth + casterExtrusion;

		float stabilizedNearDepth = candidateNearDepth;
		float stabilizedFarDepth = candidateFarDepth;
		if (shadowZHysteresis_) {
			applyShadowZHysteresis(
				candidateNearDepth, candidateFarDepth,
				shadowZDeadZoneRatio_,
				shadowZNearTightenRatio_,
				shadowZFarTightenRatio_,
				shadowZNearTightenMinStep_,
				shadowZFarTightenMinStep_,
				shadowPass_.zHysteresisValidByCascade[cascadeIndex],
				shadowPass_.zNearDepthByCascade[cascadeIndex],
				shadowPass_.zFarDepthByCascade[cascadeIndex],
				stabilizedNearDepth, stabilizedFarDepth);
		} 
		else {
			shadowPass_.zHysteresisValidByCascade[cascadeIndex] = false;
			shadowPass_.zNearDepthByCascade[cascadeIndex] = candidateNearDepth;
			shadowPass_.zFarDepthByCascade[cascadeIndex] = candidateFarDepth;
		}

		eye += lightDir * stabilizedNearDepth;
		const glm::vec3 lookAtTarget = receiverCenter + lightDir * stabilizedNearDepth;
		lightView = glm::lookAt(eye, lookAtTarget, upRef);

		lsMin = glm::vec3(std::numeric_limits<float>::max());
		lsMax = glm::vec3(-std::numeric_limits<float>::max());
		for (const auto& point : receiverPoints) {
			const glm::vec3 p = glm::vec3(lightView * glm::vec4(point, 1.0f));
			lsMin = glm::min(lsMin, p);
			lsMax = glm::max(lsMax, p);
		}

		const float extentX = std::max(0.001f, lsMax.x - lsMin.x);
		const float extentY = std::max(0.001f, lsMax.y - lsMin.y);
		const float xyPadding = std::max(extentX, extentY) * 0.02f;
		float left = lsMin.x - xyPadding;
		float right = lsMax.x + xyPadding;
		float bottom = lsMin.y - xyPadding;
		float top = lsMax.y + xyPadding;
		if (shadowTexelSnapping_) applyTexelSnapping(left, right, bottom, top, shadowPass_.mapSize);

		const float nearPlane = 0.001f;
		const float farPlane = std::max(nearPlane + 1.0f, stabilizedFarDepth - stabilizedNearDepth);
		glm::mat4 lightProj = glm::ortho(left, right, bottom, top, nearPlane, farPlane);
		lightProj[1][1] *= -1.0f;

		auto& cameraParams = shadowPass_.cascadeCameraParams[cascadeIndex];
		cameraParams.u_ViewMatrix = lightView;
		cameraParams.u_ProjectionMatrix = lightProj;
		cameraParams.u_Camera = eye;
		cameraParams.u_Exposure = 1.0f;
		lightMgr_->params.u_ShadowViewProjection[cascadeIndex] = lightProj * lightView;

		auto& cameraUbo = shadowPass_.cameraUniformBuffers[rgFrameIndex_][cascadeIndex];
		if (cameraUbo.buffer) {
			VK_CHECK_RESULT(cameraUbo.map());
			std::memcpy(cameraUbo.mapped, &cameraParams, sizeof(cameraParams));
			cameraUbo.unmap();
		}
		cascadeHasValidFit[cascadeIndex] = true;
	}

	int firstValidCascade = -1;
	for (uint32_t i = 0; i < cascadeCount; ++i) {
		if (cascadeHasValidFit[i]) {
			firstValidCascade = static_cast<int>(i);
			break;
		}
	}
	if (firstValidCascade < 0) {
		// 本帧没有任何可用级联拟合时直接关闭阴影，避免使用跨帧残留矩阵造成闪烁或分界线。
		lightMgr_->params.u_ShadowEnabled = 0;
		lightMgr_->uploadParams2Gpu();
		return;
	}

	for (uint32_t cascadeIndex = 0; cascadeIndex < cascadeCount; ++cascadeIndex) {
		if (cascadeHasValidFit[cascadeIndex]) continue;

		int fallbackCascade = static_cast<int>(cascadeIndex) - 1;
		while (fallbackCascade >= 0 && !cascadeHasValidFit[fallbackCascade]) {
			--fallbackCascade;
		}
		if (fallbackCascade < 0) fallbackCascade = firstValidCascade;

		// 无有效 receiver 的级联复用最近有效级联，保证 split 切换时不会采样到未初始化参数。
		lightMgr_->params.u_ShadowViewProjection[cascadeIndex] = lightMgr_->params.u_ShadowViewProjection[fallbackCascade];
		shadowPass_.cascadeCameraParams[cascadeIndex] = shadowPass_.cascadeCameraParams[fallbackCascade];

		auto& cameraUbo = shadowPass_.cameraUniformBuffers[rgFrameIndex_][cascadeIndex];
		if (cameraUbo.buffer) {
			VK_CHECK_RESULT(cameraUbo.map());
			std::memcpy(cameraUbo.mapped, &shadowPass_.cascadeCameraParams[cascadeIndex], sizeof(CameraUniforms));
			cameraUbo.unmap();
		}
	}

	lightMgr_->params.u_ShadowEnabled = 1;
	lightMgr_->uploadParams2Gpu();
}

void VulkanGLTFSampleViewer::recordVsmBlurPass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("Shadow.VsmBlurPass");
	if (constantValue_.shadowMode() != SHADOW_MODE_VSM) return;
	if (!shadowPass_.blurRenderPass || !shadowPass_.blurPipelineLayout) return;
	if (!shadowPass_.blurXPipeline || !shadowPass_.blurYPipeline) return;

	const uint32_t cascadeCount = std::clamp(shadowPass_.cascadeCount, 1u, uint32_t(SHADOW_CASCADE_MAX));
	const VkViewport viewport = vks::initializers::viewport(
		static_cast<float>(shadowPass_.mapSize),
		static_cast<float>(shadowPass_.mapSize),
		0.0f, 1.0f);
	const VkRect2D scissor = vks::initializers::rect2D(shadowPass_.mapSize, shadowPass_.mapSize, 0, 0);

	ShadowBlurPushConst blurPush{};
	blurPush.texelSize = glm::vec2(1.0f / float(shadowPass_.mapSize), 1.0f / float(shadowPass_.mapSize));
	blurPush.misc.x = 2;
	blurPush.misc.y = 0;

	for (uint32_t cascadeIndex = 0; cascadeIndex < cascadeCount; ++cascadeIndex) {
		if (!shadowPass_.blurXFramebuffers[cascadeIndex] || !shadowPass_.blurYFramebuffers[cascadeIndex]) continue;
		if (!shadowPass_.blurXDescriptorSets[cascadeIndex] || !shadowPass_.blurYDescriptorSets[cascadeIndex]) continue;

		VkRenderPassBeginInfo blurBeginInfo = vks::initializers::renderPassBeginInfo();
		blurBeginInfo.renderPass = shadowPass_.blurRenderPass;
		blurBeginInfo.renderArea.offset = { 0, 0 };
		blurBeginInfo.renderArea.extent = { shadowPass_.mapSize, shadowPass_.mapSize };
		blurBeginInfo.clearValueCount = 0;
		blurBeginInfo.pClearValues = nullptr;

		if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "ShadowBlurX.Cascade." + std::to_string(cascadeIndex));
		blurBeginInfo.framebuffer = shadowPass_.blurXFramebuffers[cascadeIndex];
		vkCmdBeginRenderPass(cmd, &blurBeginInfo, VK_SUBPASS_CONTENTS_INLINE);
		{
			vkCmdSetViewport(cmd, 0, 1, &viewport);
			vkCmdSetScissor(cmd, 0, 1, &scissor);
			vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, shadowPass_.blurXPipeline);
			vkCmdBindDescriptorSets(
				cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
				shadowPass_.blurPipelineLayout,
				0, 1, &shadowPass_.blurXDescriptorSets[cascadeIndex],
				0, nullptr);
			vkCmdPushConstants(
				cmd, shadowPass_.blurPipelineLayout,
				VK_SHADER_STAGE_FRAGMENT_BIT,
				0, sizeof(ShadowBlurPushConst), &blurPush);
			vkCmdDraw(cmd, 3, 1, 0, 0);
		}
		vkCmdEndRenderPass(cmd);
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);

		if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "ShadowBlurY.Cascade." + std::to_string(cascadeIndex));
		blurBeginInfo.framebuffer = shadowPass_.blurYFramebuffers[cascadeIndex];
		vkCmdBeginRenderPass(cmd, &blurBeginInfo, VK_SUBPASS_CONTENTS_INLINE);
		{
			vkCmdSetViewport(cmd, 0, 1, &viewport);
			vkCmdSetScissor(cmd, 0, 1, &scissor);
			vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, shadowPass_.blurYPipeline);
			vkCmdBindDescriptorSets(
				cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
				shadowPass_.blurPipelineLayout,
				0, 1, &shadowPass_.blurYDescriptorSets[cascadeIndex],
				0, nullptr);
			vkCmdPushConstants(
				cmd, shadowPass_.blurPipelineLayout,
				VK_SHADER_STAGE_FRAGMENT_BIT,
				0, sizeof(ShadowBlurPushConst), &blurPush);
			vkCmdDraw(cmd, 3, 1, 0, 0);
		}
		vkCmdEndRenderPass(cmd);
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
	}
}

void VulkanGLTFSampleViewer::recordShadowOpaqueCasterPass(VkCommandBuffer cmd, std::vector<SceneDrawBatch>& sceneBatches)
{
	TIMEPROFILE_SCOPE_INTERVAL("Shadow.CasterPass");
	if (!shadowPass_.pipeline || !shadowPass_.pipelineLayout || !shadowPass_.opaqueRenderPass) return;

	updateShadowCamera();

	const uint32_t frameIndex = rgFrameIndex_;
	const bool useGpuDrivenOpaque =
		gpuDrivenEnabled_ &&
		gpuDrivenResources_ &&
		gpuDrivenResources_->isReady() &&
		gpuDrivenResources_->getShadowGraphicsPipeline(GpuDrivenDrawQueue::Opaque) != VK_NULL_HANDLE &&
		gpuDrivenResources_->getShadowMaxDrawCount(frameIndex, GpuDrivenDrawQueue::Opaque) > 0;

	const uint32_t cascadeCount = std::clamp(shadowPass_.cascadeCount, 1u, uint32_t(SHADOW_CASCADE_MAX));
	const VkViewport viewport = vks::initializers::viewport(
		static_cast<float>(shadowPass_.mapSize),
		static_cast<float>(shadowPass_.mapSize),
		0.0f, 1.0f);
	const VkRect2D scissor = vks::initializers::rect2D(shadowPass_.mapSize, shadowPass_.mapSize, 0, 0);

	for (uint32_t cascadeIndex = 0; cascadeIndex < cascadeCount; ++cascadeIndex) {
		if (!shadowPass_.framebuffers[cascadeIndex]) continue;
		if (!shadowPass_.cameraDescriptorSets[rgFrameIndex_][cascadeIndex]) continue;

		std::array<VkClearValue, 2> clearValues{};
		clearValues[0].color = { { 1.0f, 1.0f, 0.0f, 0.0f } };
		clearValues[1].depthStencil = { 1.0f, 0 };

		VkRenderPassBeginInfo renderPassBeginInfo = vks::initializers::renderPassBeginInfo();
		renderPassBeginInfo.renderPass = shadowPass_.opaqueRenderPass;
		renderPassBeginInfo.renderArea.offset = { 0, 0 };
		renderPassBeginInfo.renderArea.extent = { shadowPass_.mapSize, shadowPass_.mapSize };
		renderPassBeginInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
		renderPassBeginInfo.pClearValues = clearValues.data();
		renderPassBeginInfo.framebuffer = shadowPass_.framebuffers[cascadeIndex];

		if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "ShadowPass.Cascade." + std::to_string(cascadeIndex));
		vkCmdBeginRenderPass(cmd, &renderPassBeginInfo, VK_SUBPASS_CONTENTS_INLINE);
		{
			vkCmdSetViewport(cmd, 0, 1, &viewport);
			vkCmdSetScissor(cmd, 0, 1, &scissor);

			if (useGpuDrivenOpaque && enviroment_ && lightMgr_) {
				VkDescriptorSet gdrDescriptorSet = gpuDrivenResources_->getGraphicsDescriptorSet(frameIndex);
				VkPipeline gdrShadowPipeline = gpuDrivenResources_->getShadowGraphicsPipeline(GpuDrivenDrawQueue::Opaque);
				VkBuffer indirectBuffer = gpuDrivenResources_->getShadowIndirectCmdBuffer(frameIndex, GpuDrivenDrawQueue::Opaque);
				VkBuffer drawCountBuffer = gpuDrivenResources_->getShadowDrawCountBuffer(frameIndex, GpuDrivenDrawQueue::Opaque);
				const uint32_t maxDrawCount = gpuDrivenResources_->getShadowMaxDrawCount(frameIndex, GpuDrivenDrawQueue::Opaque);
				if (gdrDescriptorSet && gdrShadowPipeline && indirectBuffer && drawCountBuffer && maxDrawCount > 0) {
					std::array<VkDescriptorSet, 4> descriptorSets = {
						enviroment_->getDescriptorSet(),
						shadowPass_.cameraDescriptorSets[rgFrameIndex_][cascadeIndex],
						lightMgr_->getDescriptorSet(),
						gdrDescriptorSet
					};

					vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, gdrShadowPipeline);
					vkCmdBindDescriptorSets(
						cmd,
						VK_PIPELINE_BIND_POINT_GRAPHICS,
						gpuDrivenResources_->getGraphicsPipelineLayout(),
						ENVIROMENT_SET,
						static_cast<uint32_t>(descriptorSets.size()),
						descriptorSets.data(),
						0,
						nullptr);
					if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "ShadowOpaquePass.Draw.GpuDrivenIndirectCount");
					vkCmdDrawIndirectCount(
						cmd,
						indirectBuffer,
						0,
						drawCountBuffer,
						0,
						maxDrawCount,
						static_cast<uint32_t>(gpuDrivenResources_->getIndirectCmdStride()));
					if (debugLabel_) debugLabel_->endCmdLabel(cmd);
				}
			}

			VkPipeline activeShadowPipeline = VK_NULL_HANDLE;
			auto bindShadowPipeline = [&](VkPipeline pipeline) {
				if (activeShadowPipeline == pipeline) return;
				vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
				vkCmdBindDescriptorSets(
					cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
					shadowPass_.pipelineLayout,
					CAMERA_SET, 1, &shadowPass_.cameraDescriptorSets[rgFrameIndex_][cascadeIndex],
					0, nullptr);
				activeShadowPipeline = pipeline;
			};

			for (auto& batch : sceneBatches) {
				if (!batch.model) continue;
				const Geometry* geometry = batch.model->geometry_.get();
				if (!geometry) continue;
				VkDeviceSize offsets[1] = { 0 };
				vkCmdBindVertexBuffers(cmd, 0, 1, &geometry->vertexBuffer.buffer, offsets);
				vkCmdBindIndexBuffer(cmd, geometry->indexBuffer.buffer, 0, VK_INDEX_TYPE_UINT32);

				if (!batch.model->hasSkin()) continue;
				if (batch.drawables.opaqueQueue_.empty()) continue;
				bindShadowPipeline(shadowPass_.pipeline);
				for (auto& drawable : batch.drawables.opaqueQueue_) drawable.draw(cmd, shadowPass_.pipelineLayout);
			}
		}
		vkCmdEndRenderPass(cmd);
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
	}
}

void VulkanGLTFSampleViewer::recordShadowCutoutCasterPass(VkCommandBuffer cmd, std::vector<SceneDrawBatch>& sceneBatches)
{
	TIMEPROFILE_SCOPE_INTERVAL("Shadow.CutoutCasterPass");
	if (!shadowPass_.cutoutPipeline || !shadowPass_.pipelineLayout || !shadowPass_.cutoutRenderPass) return;

	updateShadowCamera();

	const uint32_t frameIndex = rgFrameIndex_;
	const bool useGpuDrivenCutout =
		gpuDrivenEnabled_ &&
		gpuDrivenResources_ &&
		gpuDrivenResources_->isReady() &&
		gpuDrivenResources_->getShadowGraphicsPipeline(GpuDrivenDrawQueue::Cutout) != VK_NULL_HANDLE &&
		gpuDrivenResources_->getShadowMaxDrawCount(frameIndex, GpuDrivenDrawQueue::Cutout) > 0;

	const uint32_t cascadeCount = std::clamp(shadowPass_.cascadeCount, 1u, uint32_t(SHADOW_CASCADE_MAX));
	const VkViewport viewport = vks::initializers::viewport(
		static_cast<float>(shadowPass_.mapSize),
		static_cast<float>(shadowPass_.mapSize),
		0.0f, 1.0f);
	const VkRect2D scissor = vks::initializers::rect2D(shadowPass_.mapSize, shadowPass_.mapSize, 0, 0);

	for (uint32_t cascadeIndex = 0; cascadeIndex < cascadeCount; ++cascadeIndex) {
		if (!shadowPass_.framebuffers[cascadeIndex]) continue;
		if (!shadowPass_.cameraDescriptorSets[rgFrameIndex_][cascadeIndex]) continue;

		std::array<VkClearValue, 2> clearValues{};
		clearValues[0].color = { { 1.0f, 1.0f, 0.0f, 0.0f } };
		clearValues[1].depthStencil = { 1.0f, 0 };

		VkRenderPassBeginInfo renderPassBeginInfo = vks::initializers::renderPassBeginInfo();
		renderPassBeginInfo.renderPass = shadowPass_.cutoutRenderPass;
		renderPassBeginInfo.renderArea.offset = { 0, 0 };
		renderPassBeginInfo.renderArea.extent = { shadowPass_.mapSize, shadowPass_.mapSize };
		renderPassBeginInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
		renderPassBeginInfo.pClearValues = clearValues.data();
		renderPassBeginInfo.framebuffer = shadowPass_.framebuffers[cascadeIndex];

		if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "ShadowCutoutPass.Cascade." + std::to_string(cascadeIndex));
		vkCmdBeginRenderPass(cmd, &renderPassBeginInfo, VK_SUBPASS_CONTENTS_INLINE);
		{
			vkCmdSetViewport(cmd, 0, 1, &viewport);
			vkCmdSetScissor(cmd, 0, 1, &scissor);

			if (useGpuDrivenCutout && enviroment_ && lightMgr_) {
				VkDescriptorSet gdrDescriptorSet = gpuDrivenResources_->getGraphicsDescriptorSet(frameIndex);
				VkPipeline gdrShadowPipeline = gpuDrivenResources_->getShadowGraphicsPipeline(GpuDrivenDrawQueue::Cutout);
				VkBuffer indirectBuffer = gpuDrivenResources_->getShadowIndirectCmdBuffer(frameIndex, GpuDrivenDrawQueue::Cutout);
				VkBuffer drawCountBuffer = gpuDrivenResources_->getShadowDrawCountBuffer(frameIndex, GpuDrivenDrawQueue::Cutout);
				const uint32_t maxDrawCount = gpuDrivenResources_->getShadowMaxDrawCount(frameIndex, GpuDrivenDrawQueue::Cutout);
				if (gdrDescriptorSet && gdrShadowPipeline && indirectBuffer && drawCountBuffer && maxDrawCount > 0) {
					std::array<VkDescriptorSet, 4> descriptorSets = {
						enviroment_->getDescriptorSet(),
						shadowPass_.cameraDescriptorSets[rgFrameIndex_][cascadeIndex],
						lightMgr_->getDescriptorSet(),
						gdrDescriptorSet
					};

					vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, gdrShadowPipeline);
					vkCmdBindDescriptorSets(
						cmd,
						VK_PIPELINE_BIND_POINT_GRAPHICS,
						gpuDrivenResources_->getGraphicsPipelineLayout(),
						ENVIROMENT_SET,
						static_cast<uint32_t>(descriptorSets.size()),
						descriptorSets.data(),
						0,
						nullptr);
					if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "ShadowCutoutPass.Draw.GpuDrivenIndirectCount");
					vkCmdDrawIndirectCount(
						cmd,
						indirectBuffer,
						0,
						drawCountBuffer,
						0,
						maxDrawCount,
						static_cast<uint32_t>(gpuDrivenResources_->getIndirectCmdStride()));
					if (debugLabel_) debugLabel_->endCmdLabel(cmd);
				}
			}

			if (!useGpuDrivenCutout) {
				vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, shadowPass_.cutoutPipeline);
				vkCmdBindDescriptorSets(
					cmd,
					VK_PIPELINE_BIND_POINT_GRAPHICS,
					shadowPass_.pipelineLayout,
					CAMERA_SET, 1, &shadowPass_.cameraDescriptorSets[rgFrameIndex_][cascadeIndex],
					0, nullptr);
			}

			for (auto& batch : sceneBatches) {
				if (!batch.model || batch.model->hasSkin()) continue;
				if (batch.drawables.cutoutQueue_.empty()) continue;
				if (useGpuDrivenCutout) continue;

				const Geometry* geometry = batch.model->geometry_.get();
				if (!geometry) continue;
				VkDeviceSize offsets[1] = { 0 };
				vkCmdBindVertexBuffers(cmd, 0, 1, &geometry->vertexBuffer.buffer, offsets);
				vkCmdBindIndexBuffer(cmd, geometry->indexBuffer.buffer, 0, VK_INDEX_TYPE_UINT32);
				for (auto& drawable : batch.drawables.cutoutQueue_) drawable.draw(cmd, shadowPass_.pipelineLayout);
			}
		}
		vkCmdEndRenderPass(cmd);
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
	}
}

void VulkanGLTFSampleViewer::recordShadowCasterPass(VkCommandBuffer cmd, std::vector<SceneDrawBatch>& sceneBatches)
{
	recordShadowOpaqueCasterPass(cmd, sceneBatches);
	recordShadowCutoutCasterPass(cmd, sceneBatches);
}
