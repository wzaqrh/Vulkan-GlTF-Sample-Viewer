#include "VulkanGLTFSampleViewer.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace
{
struct FrustumPlane
{
	glm::vec3 normal = glm::vec3(0.0f, 0.0f, 1.0f);
	float d = 0.0f;
};

std::array<glm::vec3, 8> getBBoxCorners(const BoundingBox& bbox)
{
	return {
		glm::vec3(bbox.min.x, bbox.min.y, bbox.min.z),
		glm::vec3(bbox.max.x, bbox.min.y, bbox.min.z),
		glm::vec3(bbox.min.x, bbox.max.y, bbox.min.z),
		glm::vec3(bbox.max.x, bbox.max.y, bbox.min.z),
		glm::vec3(bbox.min.x, bbox.min.y, bbox.max.z),
		glm::vec3(bbox.max.x, bbox.min.y, bbox.max.z),
		glm::vec3(bbox.min.x, bbox.max.y, bbox.max.z),
		glm::vec3(bbox.max.x, bbox.max.y, bbox.max.z),
	};
}

std::array<FrustumPlane, 6> buildFrustumPlanes(const glm::mat4& vp)
{
	std::array<FrustumPlane, 6> planes = {};
	auto writePlane = [&planes](int idx, const glm::vec4& p) {
		const glm::vec3 n(p.x, p.y, p.z);
		const float len = glm::length(n);
		if (len < 1e-6f) return;
		planes[idx].normal = n / len;
		planes[idx].d = p.w / len;
	};

	writePlane(0, glm::vec4(vp[0][3] + vp[0][0], vp[1][3] + vp[1][0], vp[2][3] + vp[2][0], vp[3][3] + vp[3][0]));
	writePlane(1, glm::vec4(vp[0][3] - vp[0][0], vp[1][3] - vp[1][0], vp[2][3] - vp[2][0], vp[3][3] - vp[3][0]));
	writePlane(2, glm::vec4(vp[0][3] - vp[0][1], vp[1][3] - vp[1][1], vp[2][3] - vp[2][1], vp[3][3] - vp[3][1]));
	writePlane(3, glm::vec4(vp[0][3] + vp[0][1], vp[1][3] + vp[1][1], vp[2][3] + vp[2][1], vp[3][3] + vp[3][1]));
#if GLM_DEPTH_CLIP_SPACE == GLM_DEPTH_ZERO_TO_ONE
	writePlane(4, glm::vec4(vp[0][2], vp[1][2], vp[2][2], vp[3][2]));
#else
	writePlane(4, glm::vec4(vp[0][3] + vp[0][2], vp[1][3] + vp[1][2], vp[2][3] + vp[2][2], vp[3][3] + vp[3][2]));
#endif
	writePlane(5, glm::vec4(vp[0][3] - vp[0][2], vp[1][3] - vp[1][2], vp[2][3] - vp[2][2], vp[3][3] - vp[3][2]));
	return planes;
}

float signedDistance(const FrustumPlane& plane, const glm::vec3& point)
{
	return glm::dot(plane.normal, point) + plane.d;
}

bool intersectsFrustumAndBBox(const std::array<FrustumPlane, 6>& planes, const BoundingBox& bbox)
{
	if (!bbox) return false;
	for (const auto& plane : planes) {
		const glm::vec3 p(
			plane.normal.x >= 0.0f ? bbox.max.x : bbox.min.x,
			plane.normal.y >= 0.0f ? bbox.max.y : bbox.min.y,
			plane.normal.z >= 0.0f ? bbox.max.z : bbox.min.z
		);
		if (signedDistance(plane, p) < 0.0f) return false;
	}
	return true;
}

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
	const auto corners = getBBoxCorners(bbox);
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

bool intersectsViewDepthRange(const BoundingBox& bbox, const glm::mat4& viewMatrix, float rangeNear, float rangeFar)
{
	float minDepth = 0.0f;
	float maxDepth = 0.0f;
	if (!computeViewDepthRange(bbox, viewMatrix, minDepth, maxDepth)) return false;
	return !(maxDepth < rangeNear || minDepth > rangeFar);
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

bool ShadowPassResources::createDepthSampler(VkDevice device)
{
	assert(device);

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
	VK_CHECK_RESULT(vkCreateSampler(device, &samplerCI, nullptr, &depthSampler));
	return true;
}

bool ShadowPassResources::createRenderPass(VkDevice device, VkFormat depthFormat)
{
	assert(device);

	VkAttachmentDescription attachment{};
	attachment.format = depthFormat;
	attachment.samples = VK_SAMPLE_COUNT_1_BIT;
	attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
	attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
	attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
	attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
	attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	attachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;

	VkAttachmentReference depthRef{};
	depthRef.attachment = 0;
	depthRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

	VkSubpassDescription subpass{};
	subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
	subpass.pDepthStencilAttachment = &depthRef;

	std::array<VkSubpassDependency, 2> dependencies{};
	dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
	dependencies[0].dstSubpass = 0;
	dependencies[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
	dependencies[0].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
	dependencies[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
	dependencies[0].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
	dependencies[0].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

	dependencies[1].srcSubpass = 0;
	dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
	dependencies[1].srcStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
	dependencies[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
	dependencies[1].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
	dependencies[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
	dependencies[1].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

	VkRenderPassCreateInfo renderPassInfo = vks::initializers::renderPassCreateInfo();
	renderPassInfo.attachmentCount = 1;
	renderPassInfo.pAttachments = &attachment;
	renderPassInfo.subpassCount = 1;
	renderPassInfo.pSubpasses = &subpass;
	renderPassInfo.dependencyCount = static_cast<uint32_t>(dependencies.size());
	renderPassInfo.pDependencies = dependencies.data();
	VK_CHECK_RESULT(vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass));
	return true;
}

bool ShadowPassResources::createFramebuffers(VkDevice device)
{
	assert(device);
	assert(renderPass);

	for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
		VkFramebufferCreateInfo frameBufferCI = vks::initializers::framebufferCreateInfo();
		frameBufferCI.renderPass = renderPass;
		frameBufferCI.attachmentCount = 1;
		frameBufferCI.pAttachments = &depthLayerViews[i];
		frameBufferCI.width = mapSize;
		frameBufferCI.height = mapSize;
		frameBufferCI.layers = 1;
		VK_CHECK_RESULT(vkCreateFramebuffer(device, &frameBufferCI, nullptr, &framebuffers[i]));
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

	for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
		VkDescriptorSetAllocateInfo allocInfo = vks::initializers::descriptorSetAllocateInfo(descriptorPoolIn, &cameraDescriptorSetLayout, 1);
		VK_CHECK_RESULT(vkAllocateDescriptorSets(device, &allocInfo, &cameraDescriptorSets[i]));
		VK_CHECK_RESULT(vulkanDevice->createBuffer(
			VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			&cameraUniformBuffers[i],
			sizeof(CameraUniforms)));

		VkWriteDescriptorSet write = vks::initializers::writeDescriptorSet(
			cameraDescriptorSets[i],
			VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
			CAMERA_BINDING,
			&cameraUniformBuffers[i].descriptor);
		vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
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
	assert(renderPass);
	assert(shaderMgr);
	assert(model);

	VkPipelineVertexInputStateCreateInfo vertexInputStateCI = vks::initializers::pipelineVertexInputStateCreateInfo();
	const std::vector<VkVertexInputBindingDescription> vertexInputBindings = {
		vks::initializers::vertexInputBindingDescription(0, sizeof(AnimatedModel::Vertex), VK_VERTEX_INPUT_RATE_VERTEX),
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
	VkPipelineColorBlendStateCreateInfo colorBlendStateCI = vks::initializers::pipelineColorBlendStateCreateInfo(0, nullptr);

	VkPipelineShaderStageCreateInfo shaderStage = shaderMgr->loadShaderStage("shadow_caster.vert", shaderMacros);
	std::vector<VkSpecializationMapEntry> constantEntries;
	constantEntries.reserve(ConstantValue::kCount);
	for (size_t constantId = 0; constantId < ConstantValue::kCount; ++constantId) {
		constantEntries.push_back(vks::initializers::specializationMapEntry(
			static_cast<uint32_t>(constantId),
			static_cast<uint32_t>(sizeof(int) * constantId),
			sizeof(int)));
	}
	VkSpecializationInfo specInfo = vks::initializers::specializationInfo(constantEntries, constantValue.byteSize(), constantValue.data());
	shaderStage.pSpecializationInfo = &specInfo;

	VkGraphicsPipelineCreateInfo pipelineCI = vks::initializers::pipelineCreateInfo(pipelineLayout, renderPass, 0);
	pipelineCI.pVertexInputState = &vertexInputStateCI;
	pipelineCI.pInputAssemblyState = &inputAssemblyStateCI;
	pipelineCI.pRasterizationState = &rasterizationStateCI;
	pipelineCI.pColorBlendState = &colorBlendStateCI;
	pipelineCI.pMultisampleState = &multisampleStateCI;
	pipelineCI.pViewportState = &viewportStateCI;
	pipelineCI.pDepthStencilState = &depthStencilStateCI;
	pipelineCI.pDynamicState = &dynamicStateCI;
	pipelineCI.stageCount = 1;
	pipelineCI.pStages = &shaderStage;
	VK_CHECK_RESULT(vkCreateGraphicsPipelines(device, pipelineCache, 1, &pipelineCI, nullptr, &pipeline));
	return true;
}

void ShadowPassResources::applyDebugLabels(GLTFDebugLabelHelper* debugLabel) const
{
	if (!debugLabel) return;

	debugLabel->setRenderPass(renderPass, "ShadowPass.RenderPass");
	debugLabel->setImage(depthImage, "ShadowPass.Depth.Image");
	debugLabel->setImageView(depthArrayView, "ShadowPass.Depth.ArrayView");
	debugLabel->setSampler(depthSampler, "ShadowPass.Depth.Sampler");
	for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
		debugLabel->setImageView(depthLayerViews[i], "ShadowPass.Depth.LayerView." + std::to_string(i));
		debugLabel->setFramebuffer(framebuffers[i], "ShadowPass.Framebuffer." + std::to_string(i));
		debugLabel->setBuffer(cameraUniformBuffers[i].buffer, "ShadowPass.Camera.UBO." + std::to_string(i));
	}
	debugLabel->setPipelineLayout(pipelineLayout, "ShadowPass.PipelineLayout");
	debugLabel->setPipeline(pipeline, "ShadowPass.Pipeline");
}

void ShadowPassResources::destroy(VkDevice device, VkDescriptorPool descriptorPoolIn)
{
	for (auto& ds : cameraDescriptorSets) {
		vkSafeFreeDescriptorSets(device, descriptorPoolIn, 1, ds);
	}
	for (auto& cameraUbo : cameraUniformBuffers) {
		cameraUbo.destroy();
	}
	for (auto& fb : framebuffers) {
		vkSafeDestroyFramebuffer(device, fb);
	}

	vkSafeDestroyPipeline(device, pipeline);
	vkSafeDestroyPipelineLayout(device, pipelineLayout);
	vkSafeDestroyRenderPass(device, renderPass);
	vkSafeDestroySampler(device, depthSampler);
	for (auto& view : depthLayerViews) {
		vkSafeDestroyImageView(device, view);
	}
	vkSafeDestroyImageView(device, depthArrayView);
	vkSafeDestroyImage(device, depthImage);
	vkSafeFreeMemory(device, depthMemory);

	descriptorPool = VK_NULL_HANDLE;
	for (auto& v : zHysteresisValidByCascade) v = false;
	for (auto& v : zNearDepthByCascade) v = 0.0f;
	for (auto& v : zFarDepthByCascade) v = 0.0f;
	for (auto& v : cascadeCameraParams) v = {};
}

bool VulkanGLTFSampleViewer::createShadowPassResources()
{
	shadowPass_.destroy(device, descriptorPool);
	shadowPass_.descriptorPool = descriptorPool;
	if (!model_ || !cameraFac_ || !mtlFac_ || !enviroment_ || !lightMgr_ || !shaderMgr_) return false;

	shadowPass_.cascadeCount = std::clamp(shadowPass_.cascadeCount, 1u, uint32_t(SHADOW_CASCADE_MAX));
	SAFE_ASSERT(shadowPass_.createDepthImage(device, vulkanDevice, depthFormat));
	SAFE_ASSERT(shadowPass_.createDepthImageViews(device, depthFormat));
	SAFE_ASSERT(shadowPass_.createDepthSampler(device));
	SAFE_ASSERT(shadowPass_.createRenderPass(device, depthFormat));
	SAFE_ASSERT(shadowPass_.createFramebuffers(device));

	lightMgr_->setShadowMap(
		shadowPass_.depthArrayView,
		shadowPass_.depthSampler,
		VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
	{
		std::vector<VkWriteDescriptorSet> writeDescriptorSet;
		lightMgr_->uploadDescriptorSet2Gpu(writeDescriptorSet);
		vkUpdateDescriptorSets(device, static_cast<uint32_t>(writeDescriptorSet.size()), writeDescriptorSet.data(), 0, nullptr);
	}

	SAFE_ASSERT(shadowPass_.createCascadeCameraResources(device, vulkanDevice, descriptorPool, cameraFac_->descriptorSetLayout));

	std::array<VkDescriptorSetLayout, SET_COUNT> descriptorSetLayouts = {
		enviroment_->descriptorSetLayout,
		cameraFac_->descriptorSetLayout,
		lightMgr_->descriptorSetLayout,
		mtlFac_->getDescriptorSetLayout(),
		model_->skeletonDSLayout
	};
	SAFE_ASSERT(shadowPass_.createPipelineLayout(device, descriptorSetLayouts));
	SAFE_ASSERT(shadowPass_.createPipeline(device, pipelineCache, shaderMgr_.get(), model_.get(), modelShaderMacros_, constantValue_));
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

	const float nearClip = std::max(0.01f, userCamera_->getNearClip());
	float farClip = userCamera_->getFarClip();
	farClip = std::max(nearClip + 0.01f, std::min(farClip, std::max(nearClip + 1.0f, shadowPass_.maxDistance)));

	std::array<float, SHADOW_CASCADE_MAX> cascadeSplits = {};
	buildCascadeSplits(nearClip, farClip, cascadeCount, shadowPass_.splitLambda, cascadeSplits);
	lightMgr_->params.u_ShadowCascadeCount = static_cast<int>(cascadeCount);
	lightMgr_->params.u_ShadowCascadeBlend = 0.0f;
	lightMgr_->params.u_ShadowMaxDistance = farClip;
	lightMgr_->params.u_ShadowSplitLambda = shadowPass_.splitLambda;
	lightMgr_->params.u_ShadowCascadeSplits = glm::vec4(farClip);
	for (uint32_t i = 0; i < cascadeCount; ++i) {
		lightMgr_->params.u_ShadowCascadeSplits[i] = cascadeSplits[i];
	}

	glm::vec3 lightDir = glm::normalize(glm::vec3(-0.6f, -1.0f, -0.2f));
	for (int i = 0; i < lightMgr_->params.u_LightCount; ++i) {
		const auto& light = lightMgr_->params.u_Lights[i];
		if (light.type == LightType_Directional) {
			lightDir = glm::normalize(light.direction);
			break;
		}
	}
	if (glm::length(lightDir) < 1e-5f) lightDir = glm::normalize(glm::vec3(-0.6f, -1.0f, -0.2f));

	const auto frustumPlanes = buildFrustumPlanes(userCamera_->getViewProjectionMatrix());
	std::vector<BoundingBox> visibleObjectBoxes;
	visibleObjectBoxes.reserve(sceneModels_.size());
	for (const auto& inst : sceneModels_) {
		if (!inst.model) continue;
		const BoundingBox worldBBox = inst.model->getWorldBBox().transform(inst.rootTransform);
		if (!worldBBox) continue;
		if (!intersectsFrustumAndBBox(frustumPlanes, worldBBox)) continue;
		visibleObjectBoxes.push_back(worldBBox);
	}
	if (visibleObjectBoxes.empty()) {
		const BoundingBox sceneBBox = getSceneBoundingBox();
		if (sceneBBox) visibleObjectBoxes.push_back(sceneBBox);
	}
	if (visibleObjectBoxes.empty()) return;

	const glm::mat4 viewMatrix = userCamera_->getViewMatrix();
	const glm::vec3 upRef = (std::abs(glm::dot(lightDir, glm::vec3(0.0f, 1.0f, 0.0f))) > 0.99f)
		? glm::vec3(1.0f, 0.0f, 0.0f)
		: glm::vec3(0.0f, 1.0f, 0.0f);

	for (uint32_t cascadeIndex = 0; cascadeIndex < cascadeCount; ++cascadeIndex) {
		const float cascadeNear = (cascadeIndex == 0) ? nearClip : cascadeSplits[cascadeIndex - 1];
		const float cascadeFar = cascadeSplits[cascadeIndex];

		std::vector<glm::vec3> receiverPoints;
		receiverPoints.reserve(visibleObjectBoxes.size() * 8);
		for (const auto& box : visibleObjectBoxes) {
			if (!intersectsViewDepthRange(box, viewMatrix, cascadeNear, cascadeFar)) continue;
			const auto corners = getBBoxCorners(box);
			receiverPoints.insert(receiverPoints.end(), corners.begin(), corners.end());
		}
		if (receiverPoints.empty()) {
			for (const auto& box : visibleObjectBoxes) {
				const auto corners = getBBoxCorners(box);
				receiverPoints.insert(receiverPoints.end(), corners.begin(), corners.end());
			}
		}
		if (receiverPoints.empty()) continue;

		BoundingBox receiverBBox;
		for (const auto& p : receiverPoints) receiverBBox.merge(p);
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
		} else {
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

		auto& cameraUbo = shadowPass_.cameraUniformBuffers[cascadeIndex];
		if (cameraUbo.buffer) {
			VK_CHECK_RESULT(cameraUbo.map());
			std::memcpy(cameraUbo.mapped, &cameraParams, sizeof(cameraParams));
			cameraUbo.unmap();
		}
	}

	lightMgr_->params.u_ShadowEnabled = 1;
	lightMgr_->uploadParams2Gpu();
}

void VulkanGLTFSampleViewer::recordShadowCasterPass(VkCommandBuffer cmd, std::vector<SceneDrawBatch>& sceneBatches)
{
	if (!shadowPass_.pipeline || !shadowPass_.pipelineLayout || !shadowPass_.renderPass) return;

	updateShadowCamera();

	const uint32_t cascadeCount = std::clamp(shadowPass_.cascadeCount, 1u, uint32_t(SHADOW_CASCADE_MAX));
	const VkViewport viewport = vks::initializers::viewport(
		static_cast<float>(shadowPass_.mapSize),
		static_cast<float>(shadowPass_.mapSize),
		0.0f, 1.0f);
	const VkRect2D scissor = vks::initializers::rect2D(shadowPass_.mapSize, shadowPass_.mapSize, 0, 0);

	for (uint32_t cascadeIndex = 0; cascadeIndex < cascadeCount; ++cascadeIndex) {
		if (!shadowPass_.framebuffers[cascadeIndex]) continue;
		if (!shadowPass_.cameraDescriptorSets[cascadeIndex]) continue;

		VkClearValue clearValue{};
		clearValue.depthStencil = { 1.0f, 0 };

		VkRenderPassBeginInfo renderPassBeginInfo = vks::initializers::renderPassBeginInfo();
		renderPassBeginInfo.renderPass = shadowPass_.renderPass;
		renderPassBeginInfo.renderArea.offset = { 0, 0 };
		renderPassBeginInfo.renderArea.extent = { shadowPass_.mapSize, shadowPass_.mapSize };
		renderPassBeginInfo.clearValueCount = 1;
		renderPassBeginInfo.pClearValues = &clearValue;
		renderPassBeginInfo.framebuffer = shadowPass_.framebuffers[cascadeIndex];

		if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "ShadowPass.Cascade." + std::to_string(cascadeIndex));
		vkCmdBeginRenderPass(cmd, &renderPassBeginInfo, VK_SUBPASS_CONTENTS_INLINE);
		{
			vkCmdSetViewport(cmd, 0, 1, &viewport);
			vkCmdSetScissor(cmd, 0, 1, &scissor);

			vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, shadowPass_.pipeline);
			vkCmdBindDescriptorSets(
				cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
				shadowPass_.pipelineLayout,
				CAMERA_SET, 1, &shadowPass_.cameraDescriptorSets[cascadeIndex],
				0, nullptr);

			for (auto& batch : sceneBatches) {
				if (!batch.model) continue;
				VkDeviceSize offsets[1] = { 0 };
				vkCmdBindVertexBuffers(cmd, 0, 1, &batch.model->vertices.buffer, offsets);
				vkCmdBindIndexBuffer(cmd, batch.model->indices.buffer, 0, VK_INDEX_TYPE_UINT32);
				for (auto& drawable : batch.drawables.opaqueQueue_) drawable.draw(cmd, shadowPass_.pipelineLayout);
				for (auto& drawable : batch.drawables.transmissionQueue_) drawable.draw(cmd, shadowPass_.pipelineLayout);
				for (auto& drawable : batch.drawables.transparentQueue_) drawable.draw(cmd, shadowPass_.pipelineLayout);
			}
		}
		vkCmdEndRenderPass(cmd);
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
	}
}
