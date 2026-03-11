#include "VulkanGLTFSampleViewer.h"
#include "TimeProfile.h"
#include "SMAA/AreaTex.h"
#include "SMAA/SearchTex.h"
#include "RenderGraph/RunnablePasses/RenderPass.hpp"

namespace
{
struct SmaaPushConstants
{
	glm::vec4 framebufferSize;
	glm::vec4 toneMapParams;
	glm::ivec4 debugParams;
};

int getShadowMapDebugCascadeIndex(int debugChannel)
{
	if (debugChannel == DEBUG_SHADOW_MAP_CASCADE_0) return 0;
	if (debugChannel == DEBUG_SHADOW_MAP_CASCADE_1) return 1;
	if (debugChannel == DEBUG_SHADOW_MAP_CASCADE_2) return 2;
	if (debugChannel == DEBUG_SHADOW_MAP_CASCADE_3) return 3;
	return -1;
}

std::array<VkClearValue, 1> buildSmaaClearColor()
{
	std::array<VkClearValue, 1> clearValues{};
	clearValues[0].color = { { 0.0f, 0.0f, 0.0f, 0.0f } };
	return clearValues;
}

std::vector<VkClearValue> buildSwapchainClearValues(bool isMSAAEnabled, VkClearColorValue clearColor)
{
	std::vector<VkClearValue> clearValues;
	if (isMSAAEnabled) {
		clearValues.resize(3);
		clearValues[0].color = clearColor;
		clearValues[1].color = clearColor;
		clearValues[2].depthStencil = { 1.0f, 0 };
	} else {
		clearValues.resize(2);
		clearValues[0].color = clearColor;
		clearValues[1].depthStencil = { 1.0f, 0 };
	}
	return clearValues;
}

void writeSmaaDescriptorSet(
	VkDevice device,
	VkDescriptorSet descriptorSet,
	const VkDescriptorImageInfo& tex0,
	const VkDescriptorImageInfo& tex1,
	const VkDescriptorImageInfo& tex2)
{
	VkDescriptorImageInfo tex0Write = tex0;
	VkDescriptorImageInfo tex1Write = tex1;
	VkDescriptorImageInfo tex2Write = tex2;
	std::array<VkWriteDescriptorSet, 3> writes = {
		vks::initializers::writeDescriptorSet(descriptorSet, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 0, &tex0Write),
		vks::initializers::writeDescriptorSet(descriptorSet, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, &tex1Write),
		vks::initializers::writeDescriptorSet(descriptorSet, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2, &tex2Write),
	};
	vkUpdateDescriptorSets(device, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
}
}

void SMAAPassResources::destroy(VkDevice device, VkDescriptorPool descriptorPool)
{
	vkSafeFreeDescriptorSets(device, descriptorPool, 1, edgeDescriptorSet);
	vkSafeFreeDescriptorSets(device, descriptorPool, 1, blendDescriptorSet);
	vkSafeFreeDescriptorSets(device, descriptorPool, 1, neighborhoodDescriptorSet);
	vkSafeFreeDescriptorSets(device, descriptorPool, 1, debugSceneDescriptorSet);
	vkSafeFreeDescriptorSets(device, descriptorPool, 1, debugEdgeDescriptorSet);
	vkSafeFreeDescriptorSets(device, descriptorPool, 1, debugBlendDescriptorSet);
	for (auto& descriptorSet : debugShadowDepthDescriptorSets) {
		vkSafeFreeDescriptorSets(device, descriptorPool, 1, descriptorSet);
	}
	for (auto& descriptorSet : debugShadowMomentsDescriptorSets) {
		vkSafeFreeDescriptorSets(device, descriptorPool, 1, descriptorSet);
	}

	vkSafeDestroyPipeline(device, edgePipeline);
	vkSafeDestroyPipeline(device, blendPipeline);
	vkSafeDestroyPipeline(device, neighborhoodPipeline);
	vkSafeDestroyPipeline(device, debugDisplayPipeline);
	vkSafeDestroyPipeline(device, edgePipelinePure);
	vkSafeDestroyPipeline(device, blendPipelinePure);
	vkSafeDestroyPipeline(device, neighborhoodPipelinePure);
	vkSafeDestroyPipeline(device, debugDisplayPipelinePure);
	edgePipelinePurePass = VK_NULL_HANDLE;
	blendPipelinePurePass = VK_NULL_HANDLE;
	neighborhoodPipelinePurePass = VK_NULL_HANDLE;
	debugDisplayPipelinePurePass = VK_NULL_HANDLE;
	vkSafeDestroyPipelineLayout(device, pipelineLayout);
	vkSafeDestroyDescriptorSetLayout(device, descriptorSetLayout);

	areaTexture.destroy();
	searchTexture.destroy();
	if (sceneFramebuffer) sceneFramebuffer->destroy();
	if (edgeFramebuffer) edgeFramebuffer->destroy();
	if (blendFramebuffer) blendFramebuffer->destroy();
	sceneFramebuffer.reset();
	edgeFramebuffer.reset();
	blendFramebuffer.reset();

	isReady = false;
	isPureReady = false;
}

bool VulkanGLTFSampleViewer::createSmaaPassResources()
{
	smaaPass_.destroy(device, descriptorPool);
	if (!smaaEnabled_) return true;
	if (!shaderMgr_) return false;

	smaaPass_.sceneFramebuffer = std::make_shared<vks::Framebuffer>(vulkanDevice);
	smaaPass_.sceneFramebuffer->width = width;
	smaaPass_.sceneFramebuffer->height = height;
	smaaPass_.sceneFramebuffer->addAttachment(vks::makeAttachmentCreateInfo(
		width, height, swapChain.colorFormat,
		VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
		VK_SAMPLE_COUNT_1_BIT,
		VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
		VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
	smaaPass_.sceneFramebuffer->addAttachment(vks::makeAttachmentCreateInfo(
		width, height, depthFormat,
		VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		VK_SAMPLE_COUNT_1_BIT,
		VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
		VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
		VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_DONT_CARE));
	{
		std::vector<VkSubpassDependency> dependencies(2);
		dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
		dependencies[0].dstSubpass = 0;
		dependencies[0].srcStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dependencies[0].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dependencies[0].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		dependencies[0].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
		dependencies[0].dependencyFlags = 0;

		dependencies[1].srcSubpass = VK_SUBPASS_EXTERNAL;
		dependencies[1].dstSubpass = 0;
		dependencies[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependencies[1].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependencies[1].srcAccessMask = 0;
		dependencies[1].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;
		dependencies[1].dependencyFlags = 0;

		VK_CHECK_RESULT(smaaPass_.sceneFramebuffer->createRenderPass(dependencies));
	}
	VK_CHECK_RESULT(smaaPass_.sceneFramebuffer->createSampler(
		VK_FILTER_LINEAR,
		VK_FILTER_LINEAR,
		VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE));

	smaaPass_.edgeFramebuffer = std::make_shared<vks::Framebuffer>(vulkanDevice);
	smaaPass_.edgeFramebuffer->width = width;
	smaaPass_.edgeFramebuffer->height = height;
	smaaPass_.edgeFramebuffer->addAttachment(vks::makeAttachmentCreateInfo(
		width, height, VK_FORMAT_R8G8_UNORM,
		VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		VK_SAMPLE_COUNT_1_BIT,
		VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
		VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
	{
		std::vector<VkSubpassDependency> dependencies(2);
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

		VK_CHECK_RESULT(smaaPass_.edgeFramebuffer->createRenderPass(dependencies));
	}
	VK_CHECK_RESULT(smaaPass_.edgeFramebuffer->createSampler(
		VK_FILTER_LINEAR,
		VK_FILTER_LINEAR,
		VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE));

	smaaPass_.blendFramebuffer = std::make_shared<vks::Framebuffer>(vulkanDevice);
	smaaPass_.blendFramebuffer->width = width;
	smaaPass_.blendFramebuffer->height = height;
	smaaPass_.blendFramebuffer->addAttachment(vks::makeAttachmentCreateInfo(
		width, height, VK_FORMAT_R8G8B8A8_UNORM,
		VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		VK_SAMPLE_COUNT_1_BIT,
		VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
		VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
	{
		std::vector<VkSubpassDependency> dependencies(2);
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

		VK_CHECK_RESULT(smaaPass_.blendFramebuffer->createRenderPass(dependencies));
	}
	VK_CHECK_RESULT(smaaPass_.blendFramebuffer->createSampler(
		VK_FILTER_LINEAR,
		VK_FILTER_LINEAR,
		VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE));

	{
		vks::Texture2D::SamplerOption smaaTexSampler;
		smaaTexSampler.magFilter = VK_FILTER_LINEAR;
		smaaTexSampler.minFilter = VK_FILTER_LINEAR;
		smaaTexSampler.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
		smaaTexSampler.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
		smaaTexSampler.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
		smaaTexSampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
		smaaTexSampler.compareEnable = VK_FALSE;
		smaaTexSampler.compareOp = VK_COMPARE_OP_NEVER;
		smaaTexSampler.anisotropyEnable = VK_FALSE;

		smaaPass_.areaTexture.fromBuffer(
			const_cast<unsigned char*>(areaTexBytes),
			AREATEX_SIZE,
			VK_FORMAT_R8G8_UNORM,
			AREATEX_WIDTH,
			AREATEX_HEIGHT,
			vulkanDevice,
			queue,
			VK_IMAGE_USAGE_SAMPLED_BIT,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
			false,
			smaaTexSampler,
			false);
		smaaPass_.searchTexture.fromBuffer(
			const_cast<unsigned char*>(searchTexBytes),
			SEARCHTEX_SIZE,
			VK_FORMAT_R8_UNORM,
			SEARCHTEX_WIDTH,
			SEARCHTEX_HEIGHT,
			vulkanDevice,
			queue,
			VK_IMAGE_USAGE_SAMPLED_BIT,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
			false,
			smaaTexSampler,
			false);
	}

	{
		std::array<VkDescriptorSetLayoutBinding, 3> bindings = {
			vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, 0),
			vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, 1),
			vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, 2),
		};
		VkDescriptorSetLayoutCreateInfo layoutCI = vks::initializers::descriptorSetLayoutCreateInfo(bindings.data(), static_cast<uint32_t>(bindings.size()));
		VK_CHECK_RESULT(vkCreateDescriptorSetLayout(device, &layoutCI, nullptr, &smaaPass_.descriptorSetLayout));
	}
	{
		std::array<VkDescriptorSetLayout, 6 + SHADOW_CASCADE_MAX * 2> layouts = {
			smaaPass_.descriptorSetLayout,
			smaaPass_.descriptorSetLayout,
			smaaPass_.descriptorSetLayout,
			smaaPass_.descriptorSetLayout,
			smaaPass_.descriptorSetLayout,
			smaaPass_.descriptorSetLayout,
			smaaPass_.descriptorSetLayout,
			smaaPass_.descriptorSetLayout,
			smaaPass_.descriptorSetLayout,
			smaaPass_.descriptorSetLayout,
			smaaPass_.descriptorSetLayout,
			smaaPass_.descriptorSetLayout,
			smaaPass_.descriptorSetLayout,
			smaaPass_.descriptorSetLayout,
		};
		std::array<VkDescriptorSet, 6 + SHADOW_CASCADE_MAX * 2> sets{};
		VkDescriptorSetAllocateInfo allocInfo = vks::initializers::descriptorSetAllocateInfo(descriptorPool, layouts.data(), static_cast<uint32_t>(layouts.size()));
		VK_CHECK_RESULT(vkAllocateDescriptorSets(device, &allocInfo, sets.data()));
		smaaPass_.edgeDescriptorSet = sets[0];
		smaaPass_.blendDescriptorSet = sets[1];
		smaaPass_.neighborhoodDescriptorSet = sets[2];
		smaaPass_.debugSceneDescriptorSet = sets[3];
		smaaPass_.debugEdgeDescriptorSet = sets[4];
		smaaPass_.debugBlendDescriptorSet = sets[5];
		for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
			smaaPass_.debugShadowDepthDescriptorSets[i] = sets[6 + i];
			smaaPass_.debugShadowMomentsDescriptorSets[i] = sets[6 + SHADOW_CASCADE_MAX + i];
		}
	}

	VkDescriptorImageInfo sceneColorInfo{};
	sceneColorInfo.sampler = smaaPass_.sceneFramebuffer->sampler;
	sceneColorInfo.imageView = smaaPass_.sceneFramebuffer->attachments[0].view;
	sceneColorInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

	VkDescriptorImageInfo sceneDepthInfo{};
	sceneDepthInfo.sampler = smaaPass_.sceneFramebuffer->sampler;
	sceneDepthInfo.imageView = smaaPass_.sceneFramebuffer->attachments[1].view;
	sceneDepthInfo.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;

	VkDescriptorImageInfo edgeInfo{};
	edgeInfo.sampler = smaaPass_.edgeFramebuffer->sampler;
	edgeInfo.imageView = smaaPass_.edgeFramebuffer->attachments[0].view;
	edgeInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

	VkDescriptorImageInfo blendInfo{};
	blendInfo.sampler = smaaPass_.blendFramebuffer->sampler;
	blendInfo.imageView = smaaPass_.blendFramebuffer->attachments[0].view;
	blendInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

	VkDescriptorImageInfo areaInfo = smaaPass_.areaTexture.descriptor;
	VkDescriptorImageInfo searchInfo = smaaPass_.searchTexture.descriptor;

	writeSmaaDescriptorSet(device, smaaPass_.edgeDescriptorSet, sceneColorInfo, sceneDepthInfo, sceneColorInfo);
	writeSmaaDescriptorSet(device, smaaPass_.blendDescriptorSet, edgeInfo, areaInfo, searchInfo);
	writeSmaaDescriptorSet(device, smaaPass_.neighborhoodDescriptorSet, sceneColorInfo, blendInfo, blendInfo);
	writeSmaaDescriptorSet(device, smaaPass_.debugSceneDescriptorSet, sceneColorInfo, sceneColorInfo, sceneColorInfo);
	writeSmaaDescriptorSet(device, smaaPass_.debugEdgeDescriptorSet, edgeInfo, edgeInfo, edgeInfo);
	writeSmaaDescriptorSet(device, smaaPass_.debugBlendDescriptorSet, blendInfo, blendInfo, blendInfo);
	for (uint32_t i = 0; i < SHADOW_CASCADE_MAX; ++i) {
		VkDescriptorImageInfo depthInfo{};
		depthInfo.sampler = shadowPass_.depthSampler;
		depthInfo.imageView = shadowPass_.depthLayerViews[i];
		depthInfo.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
		writeSmaaDescriptorSet(
			device,
			smaaPass_.debugShadowDepthDescriptorSets[i],
			depthInfo,
			depthInfo,
			depthInfo);

		VkDescriptorImageInfo momentsInfo{};
		momentsInfo.sampler = shadowPass_.depthSampler;
		momentsInfo.imageView = shadowPass_.momentsLayerViews[i];
		momentsInfo.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
		writeSmaaDescriptorSet(
			device,
			smaaPass_.debugShadowMomentsDescriptorSets[i],
			momentsInfo,
			momentsInfo,
			momentsInfo);
	}

	{
		VkPipelineLayoutCreateInfo layoutCI = vks::initializers::pipelineLayoutCreateInfo(&smaaPass_.descriptorSetLayout, 1);
		VkPushConstantRange pushRange = vks::initializers::pushConstantRange(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(SmaaPushConstants), 0);
		layoutCI.pushConstantRangeCount = 1;
		layoutCI.pPushConstantRanges = &pushRange;
		VK_CHECK_RESULT(vkCreatePipelineLayout(device, &layoutCI, nullptr, &smaaPass_.pipelineLayout));
	}

	auto createPipeline = [&](const std::string& vertName, const std::string& fragName, VkRenderPass pass, VkSampleCountFlagBits sampleCount, VkPipeline& outPipeline) {
		VkPipelineVertexInputStateCreateInfo vertexInputStateCI = vks::initializers::pipelineVertexInputStateCreateInfo();
		VkPipelineInputAssemblyStateCreateInfo inputAssemblyStateCI = vks::initializers::pipelineInputAssemblyStateCreateInfo(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, 0, VK_FALSE);
		VkPipelineRasterizationStateCreateInfo rasterizationStateCI = vks::initializers::pipelineRasterizationStateCreateInfo(
			VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE, VK_FRONT_FACE_COUNTER_CLOCKWISE, 0);
		VkPipelineDepthStencilStateCreateInfo depthStencilStateCI = vks::initializers::pipelineDepthStencilStateCreateInfo(
			VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS);
		VkPipelineViewportStateCreateInfo viewportStateCI = vks::initializers::pipelineViewportStateCreateInfo(1, 1, 0);
		VkPipelineMultisampleStateCreateInfo multisampleStateCI = vks::initializers::pipelineMultisampleStateCreateInfo(sampleCount, 0);
		std::array<VkDynamicState, 2> dynamicStateEnables = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
		VkPipelineDynamicStateCreateInfo dynamicStateCI = vks::initializers::pipelineDynamicStateCreateInfo(dynamicStateEnables.data(), static_cast<uint32_t>(dynamicStateEnables.size()), 0);
		VkPipelineColorBlendAttachmentState colorBlendAttachment = vks::initializers::pipelineColorBlendAttachmentState(0xf, VK_FALSE);
		VkPipelineColorBlendStateCreateInfo colorBlendStateCI = vks::initializers::pipelineColorBlendStateCreateInfo(1, &colorBlendAttachment);

		std::array<VkPipelineShaderStageCreateInfo, 2> shaderStages = {
			shaderMgr_->loadShaderStage(vertName, modelShaderMacros_),
			shaderMgr_->loadShaderStage(fragName, modelShaderMacros_)
		};

		VkGraphicsPipelineCreateInfo pipelineCI = vks::initializers::pipelineCreateInfo(smaaPass_.pipelineLayout, pass, 0);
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
		VK_CHECK_RESULT(vkCreateGraphicsPipelines(device, pipelineCache, 1, &pipelineCI, nullptr, &outPipeline));
		return true;
	};

	SAFE_ASSERT(createPipeline("SMAAEdgeDetection.vert", "SMAAEdgeDetection.frag", smaaPass_.edgeFramebuffer->renderPass, VK_SAMPLE_COUNT_1_BIT, smaaPass_.edgePipeline));
	SAFE_ASSERT(createPipeline("SMAABlendWeight.vert", "SMAABlendWeight.frag", smaaPass_.blendFramebuffer->renderPass, VK_SAMPLE_COUNT_1_BIT, smaaPass_.blendPipeline));
	SAFE_ASSERT(createPipeline("SMAANeighborhoodBlending.vert", "SMAANeighborhoodBlending.frag", mainPass_.renderPass, sampleCount_, smaaPass_.neighborhoodPipeline));
	SAFE_ASSERT(createPipeline("SMAADebugDisplay.vert", "SMAADebugDisplay.frag", mainPass_.renderPass, sampleCount_, smaaPass_.debugDisplayPipeline));

	if (debugLabel_) {
		debugLabel_->setImage(smaaPass_.sceneFramebuffer->attachments[0].image, "SMAA.Scene.Color.Image");
		debugLabel_->setImageView(smaaPass_.sceneFramebuffer->attachments[0].view, "SMAA.Scene.Color.View");
		debugLabel_->setImage(smaaPass_.sceneFramebuffer->attachments[1].image, "SMAA.Scene.Depth.Image");
		debugLabel_->setImageView(smaaPass_.sceneFramebuffer->attachments[1].view, "SMAA.Scene.Depth.View");
		debugLabel_->setRenderPass(smaaPass_.sceneFramebuffer->renderPass, "SMAA.Scene.RenderPass");
		debugLabel_->setFramebuffer(smaaPass_.sceneFramebuffer->framebuffer, "SMAA.Scene.Framebuffer");

		debugLabel_->setImage(smaaPass_.edgeFramebuffer->attachments[0].image, "SMAA.Edge.Image");
		debugLabel_->setImageView(smaaPass_.edgeFramebuffer->attachments[0].view, "SMAA.Edge.View");
		debugLabel_->setRenderPass(smaaPass_.edgeFramebuffer->renderPass, "SMAA.Edge.RenderPass");
		debugLabel_->setFramebuffer(smaaPass_.edgeFramebuffer->framebuffer, "SMAA.Edge.Framebuffer");

		debugLabel_->setImage(smaaPass_.blendFramebuffer->attachments[0].image, "SMAA.Blend.Image");
		debugLabel_->setImageView(smaaPass_.blendFramebuffer->attachments[0].view, "SMAA.Blend.View");
		debugLabel_->setRenderPass(smaaPass_.blendFramebuffer->renderPass, "SMAA.Blend.RenderPass");
		debugLabel_->setFramebuffer(smaaPass_.blendFramebuffer->framebuffer, "SMAA.Blend.Framebuffer");

		debugLabel_->setTexture(smaaPass_.areaTexture, "SMAA.AreaTex");
		debugLabel_->setTexture(smaaPass_.searchTexture, "SMAA.SearchTex");
		debugLabel_->setPipelineLayout(smaaPass_.pipelineLayout, "SMAA.PipelineLayout");
		debugLabel_->setPipeline(smaaPass_.edgePipeline, "SMAA.Edge.Pipeline");
		debugLabel_->setPipeline(smaaPass_.blendPipeline, "SMAA.Blend.Pipeline");
		debugLabel_->setPipeline(smaaPass_.neighborhoodPipeline, "SMAA.Neighborhood.Pipeline");
		debugLabel_->setPipeline(smaaPass_.debugDisplayPipeline, "SMAA.DebugDisplay.Pipeline");
	}

	smaaPass_.isReady = true;
	return true;
}

bool VulkanGLTFSampleViewer::ensurePureSmaaPipelines(uint32_t resolvePassIndex)
{
#if !GLTF_RG_USE_PURE_MAINSCENE_PASS
	(void)resolvePassIndex;
	return true;
#else
	if (smaaPass_.isPureReady) return true;
	if (!smaaEnabled_ || !smaaPass_.isReady) return false;
	if (!shaderMgr_) return false;
	if (!rgSmaaEdgePurePass_ || !rgSmaaBlendPurePass_ || !rgSmaaResolvePurePass_) return false;

	const VkRenderPass edgePass = rgSmaaEdgePurePass_->getRenderPass(0u);
	const VkRenderPass blendPass = rgSmaaBlendPurePass_->getRenderPass(0u);
	const VkRenderPass resolvePass = rgSmaaResolvePurePass_->getRenderPass(resolvePassIndex);
	if (edgePass == VK_NULL_HANDLE || blendPass == VK_NULL_HANDLE || resolvePass == VK_NULL_HANDLE) return false;

	auto ensurePipelineForPass = [&](const std::string& vertName,
		const std::string& fragName,
		VkRenderPass pass,
		VkSampleCountFlagBits sampleCount,
		VkPipeline& inOutPipeline,
		VkRenderPass& inOutPass) -> bool
	{
		if (inOutPipeline != VK_NULL_HANDLE && inOutPass == pass) return true;
		vkSafeDestroyPipeline(device, inOutPipeline);
		inOutPass = VK_NULL_HANDLE;

		VkPipelineVertexInputStateCreateInfo vertexInputStateCI = vks::initializers::pipelineVertexInputStateCreateInfo();
		VkPipelineInputAssemblyStateCreateInfo inputAssemblyStateCI =
			vks::initializers::pipelineInputAssemblyStateCreateInfo(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, 0, VK_FALSE);
		VkPipelineRasterizationStateCreateInfo rasterizationStateCI =
			vks::initializers::pipelineRasterizationStateCreateInfo(VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE, VK_FRONT_FACE_COUNTER_CLOCKWISE, 0);
		VkPipelineDepthStencilStateCreateInfo depthStencilStateCI =
			vks::initializers::pipelineDepthStencilStateCreateInfo(VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS);
		VkPipelineViewportStateCreateInfo viewportStateCI = vks::initializers::pipelineViewportStateCreateInfo(1, 1, 0);
		VkPipelineMultisampleStateCreateInfo multisampleStateCI =
			vks::initializers::pipelineMultisampleStateCreateInfo(sampleCount, 0);
		std::array<VkDynamicState, 2> dynamicStateEnables = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
		VkPipelineDynamicStateCreateInfo dynamicStateCI =
			vks::initializers::pipelineDynamicStateCreateInfo(dynamicStateEnables.data(), static_cast<uint32_t>(dynamicStateEnables.size()), 0);
		VkPipelineColorBlendAttachmentState colorBlendAttachment =
			vks::initializers::pipelineColorBlendAttachmentState(0xf, VK_FALSE);
		VkPipelineColorBlendStateCreateInfo colorBlendStateCI =
			vks::initializers::pipelineColorBlendStateCreateInfo(1, &colorBlendAttachment);

		std::array<VkPipelineShaderStageCreateInfo, 2> shaderStages = {
			shaderMgr_->loadShaderStage(vertName, modelShaderMacros_),
			shaderMgr_->loadShaderStage(fragName, modelShaderMacros_)
		};

		VkGraphicsPipelineCreateInfo pipelineCI = vks::initializers::pipelineCreateInfo(smaaPass_.pipelineLayout, pass, 0);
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

		VkResult createResult = vkCreateGraphicsPipelines(device, pipelineCache, 1, &pipelineCI, nullptr, &inOutPipeline);
		if (createResult != VK_SUCCESS) return false;
		inOutPass = pass;
		return true;
	};

	if (!ensurePipelineForPass("SMAAEdgeDetection.vert", "SMAAEdgeDetection.frag",
		edgePass, VK_SAMPLE_COUNT_1_BIT, smaaPass_.edgePipelinePure, smaaPass_.edgePipelinePurePass)) {
		smaaPass_.isPureReady = false;
		return false;
	}
	if (!ensurePipelineForPass("SMAABlendWeight.vert", "SMAABlendWeight.frag",
		blendPass, VK_SAMPLE_COUNT_1_BIT, smaaPass_.blendPipelinePure, smaaPass_.blendPipelinePurePass)) {
		smaaPass_.isPureReady = false;
		return false;
	}
	if (!ensurePipelineForPass("SMAANeighborhoodBlending.vert", "SMAANeighborhoodBlending.frag",
		resolvePass, sampleCount_, smaaPass_.neighborhoodPipelinePure, smaaPass_.neighborhoodPipelinePurePass)) {
		smaaPass_.isPureReady = false;
		return false;
	}
	if (!ensurePipelineForPass("SMAADebugDisplay.vert", "SMAADebugDisplay.frag",
		resolvePass, sampleCount_, smaaPass_.debugDisplayPipelinePure, smaaPass_.debugDisplayPipelinePurePass)) {
		smaaPass_.isPureReady = false;
		return false;
	}
	smaaPass_.isPureReady = true;
	return true;
#endif
}

void VulkanGLTFSampleViewer::recordSmaaEdgePass(VkCommandBuffer cmd, uint32_t passWidth, uint32_t passHeight)
{
	if (!smaaEnabled_ || !smaaPass_.isReady) return;
	if (!smaaPass_.edgeFramebuffer || !smaaPass_.sceneFramebuffer) return;

#if GLTF_RG_USE_PURE_MAINSCENE_PASS
	if (rgUseLegacyMainSceneForSmaa_) {
		VkMemoryBarrier memoryBarrier{ VK_STRUCTURE_TYPE_MEMORY_BARRIER };
		memoryBarrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		memoryBarrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
		vkCmdPipelineBarrier(
			cmd,
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
			0,
			1,
			&memoryBarrier,
			0,
			nullptr,
			0,
			nullptr);
	}
	else {
		VkImageSubresourceRange colorRange{};
		colorRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		colorRange.baseMipLevel = 0u;
		colorRange.levelCount = 1u;
		colorRange.baseArrayLayer = 0u;
		colorRange.layerCount = 1u;
		vks::tools::insertImageMemoryBarrier(
			cmd,
			smaaPass_.sceneFramebuffer->attachments[0].image,
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
			VK_ACCESS_SHADER_READ_BIT,
			VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
			VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
			colorRange);

		VkImageSubresourceRange depthRange{};
		depthRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
		if (vks::tools::formatHasStencil(depthFormat)) depthRange.aspectMask |= VK_IMAGE_ASPECT_STENCIL_BIT;
		depthRange.baseMipLevel = 0u;
		depthRange.levelCount = 1u;
		depthRange.baseArrayLayer = 0u;
		depthRange.layerCount = 1u;
		vks::tools::insertImageMemoryBarrier(
			cmd,
			smaaPass_.sceneFramebuffer->attachments[1].image,
			VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
			VK_ACCESS_SHADER_READ_BIT,
			VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
			VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
			VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
			depthRange);
	}
#else
	VkMemoryBarrier memoryBarrier{ VK_STRUCTURE_TYPE_MEMORY_BARRIER };
	memoryBarrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
	memoryBarrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
	vkCmdPipelineBarrier(
		cmd,
		VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
		VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
		0,
		1,
		&memoryBarrier,
		0,
		nullptr,
		0,
		nullptr);
#endif

	const auto clearColor = buildSmaaClearColor();
	const VkViewport viewport = vks::initializers::viewport(static_cast<float>(passWidth), static_cast<float>(passHeight), 0.0f, 1.0f);
	const VkRect2D scissor = vks::initializers::rect2D(passWidth, passHeight, 0, 0);
	SmaaPushConstants pushConstants{};
	pushConstants.framebufferSize = glm::vec4(
		1.0f / static_cast<float>(passWidth),
		1.0f / static_cast<float>(passHeight),
		static_cast<float>(passWidth),
		static_cast<float>(passHeight));

	VkRenderPassBeginInfo beginInfo = vks::initializers::renderPassBeginInfo();
	beginInfo.renderPass = smaaPass_.edgeFramebuffer->renderPass;
	beginInfo.framebuffer = smaaPass_.edgeFramebuffer->framebuffer;
	beginInfo.renderArea.offset = { 0, 0 };
	beginInfo.renderArea.extent = { passWidth, passHeight };
	beginInfo.clearValueCount = static_cast<uint32_t>(clearColor.size());
	beginInfo.pClearValues = clearColor.data();

	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "SMAA.EdgeDetection");
	vkCmdBeginRenderPass(cmd, &beginInfo, VK_SUBPASS_CONTENTS_INLINE);
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	vkCmdSetScissor(cmd, 0, 1, &scissor);
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, smaaPass_.edgePipeline);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, smaaPass_.pipelineLayout, 0, 1, &smaaPass_.edgeDescriptorSet, 0, nullptr);
	vkCmdPushConstants(cmd, smaaPass_.pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(SmaaPushConstants), &pushConstants);
	vkCmdDraw(cmd, 3, 1, 0, 0);
	vkCmdEndRenderPass(cmd);
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordSmaaEdgePassPure(VkCommandBuffer cmd, uint32_t passWidth, uint32_t passHeight)
{
	if (!smaaEnabled_ || !smaaPass_.isReady) return;
	if (!smaaPass_.edgeFramebuffer || !smaaPass_.sceneFramebuffer) return;

	const VkViewport viewport = vks::initializers::viewport(static_cast<float>(passWidth), static_cast<float>(passHeight), 0.0f, 1.0f);
	const VkRect2D scissor = vks::initializers::rect2D(passWidth, passHeight, 0, 0);
	SmaaPushConstants pushConstants{};
	pushConstants.framebufferSize = glm::vec4(
		1.0f / static_cast<float>(passWidth),
		1.0f / static_cast<float>(passHeight),
		static_cast<float>(passWidth),
		static_cast<float>(passHeight));

	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "SMAA.EdgeDetection.Pure");
	if (smaaPass_.edgePipelinePure == VK_NULL_HANDLE) {
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
		return;
	}
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, smaaPass_.edgePipelinePure);
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	vkCmdSetScissor(cmd, 0, 1, &scissor);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, smaaPass_.pipelineLayout, 0, 1, &smaaPass_.edgeDescriptorSet, 0, nullptr);
	vkCmdPushConstants(cmd, smaaPass_.pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(SmaaPushConstants), &pushConstants);
	vkCmdDraw(cmd, 3, 1, 0, 0);
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordSmaaBlendPass(VkCommandBuffer cmd, uint32_t passWidth, uint32_t passHeight)
{
	if (!smaaEnabled_ || !smaaPass_.isReady) return;
	if (!smaaPass_.blendFramebuffer) return;

	const auto clearColor = buildSmaaClearColor();
	const VkViewport viewport = vks::initializers::viewport(static_cast<float>(passWidth), static_cast<float>(passHeight), 0.0f, 1.0f);
	const VkRect2D scissor = vks::initializers::rect2D(passWidth, passHeight, 0, 0);
	SmaaPushConstants pushConstants{};
	pushConstants.framebufferSize = glm::vec4(
		1.0f / static_cast<float>(passWidth),
		1.0f / static_cast<float>(passHeight),
		static_cast<float>(passWidth),
		static_cast<float>(passHeight));

	VkRenderPassBeginInfo beginInfo = vks::initializers::renderPassBeginInfo();
	beginInfo.renderPass = smaaPass_.blendFramebuffer->renderPass;
	beginInfo.framebuffer = smaaPass_.blendFramebuffer->framebuffer;
	beginInfo.renderArea.offset = { 0, 0 };
	beginInfo.renderArea.extent = { passWidth, passHeight };
	beginInfo.clearValueCount = static_cast<uint32_t>(clearColor.size());
	beginInfo.pClearValues = clearColor.data();

	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "SMAA.BlendWeight");
	vkCmdBeginRenderPass(cmd, &beginInfo, VK_SUBPASS_CONTENTS_INLINE);
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	vkCmdSetScissor(cmd, 0, 1, &scissor);
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, smaaPass_.blendPipeline);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, smaaPass_.pipelineLayout, 0, 1, &smaaPass_.blendDescriptorSet, 0, nullptr);
	vkCmdPushConstants(cmd, smaaPass_.pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(SmaaPushConstants), &pushConstants);
	vkCmdDraw(cmd, 3, 1, 0, 0);
	vkCmdEndRenderPass(cmd);
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordSmaaBlendPassPure(VkCommandBuffer cmd, uint32_t passWidth, uint32_t passHeight)
{
	if (!smaaEnabled_ || !smaaPass_.isReady) return;
	if (!smaaPass_.blendFramebuffer) return;

	const VkViewport viewport = vks::initializers::viewport(static_cast<float>(passWidth), static_cast<float>(passHeight), 0.0f, 1.0f);
	const VkRect2D scissor = vks::initializers::rect2D(passWidth, passHeight, 0, 0);
	SmaaPushConstants pushConstants{};
	pushConstants.framebufferSize = glm::vec4(
		1.0f / static_cast<float>(passWidth),
		1.0f / static_cast<float>(passHeight),
		static_cast<float>(passWidth),
		static_cast<float>(passHeight));

	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "SMAA.BlendWeight.Pure");
	if (smaaPass_.blendPipelinePure == VK_NULL_HANDLE) {
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
		return;
	}
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, smaaPass_.blendPipelinePure);
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	vkCmdSetScissor(cmd, 0, 1, &scissor);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, smaaPass_.pipelineLayout, 0, 1, &smaaPass_.blendDescriptorSet, 0, nullptr);
	vkCmdPushConstants(cmd, smaaPass_.pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(SmaaPushConstants), &pushConstants);
	vkCmdDraw(cmd, 3, 1, 0, 0);
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordSmaaResolvePass(
	VkCommandBuffer cmd,
	VkFramebuffer outputFramebuffer,
	uint32_t passWidth,
	uint32_t passHeight,
	bool drawOverlay)
{
	TIMEPROFILE_SCOPE_INTERVAL("SMAA.FullPass");
	if (!smaaEnabled_ || !smaaPass_.isReady) return;

	defaultClearColor = { { 0.886f, 0.886f, 0.886f, 1.0f } };
	const auto clearValues = buildSwapchainClearValues(isMSAAEnabled(), defaultClearColor);
	const VkViewport viewport = vks::initializers::viewport(static_cast<float>(passWidth), static_cast<float>(passHeight), 0.0f, 1.0f);
	const VkRect2D scissor = vks::initializers::rect2D(passWidth, passHeight, 0, 0);
	SmaaPushConstants pushConstants{};
	pushConstants.framebufferSize = glm::vec4(
		1.0f / static_cast<float>(passWidth),
		1.0f / static_cast<float>(passHeight),
		static_cast<float>(passWidth),
		static_cast<float>(passHeight));
	pushConstants.toneMapParams.x = userCamera_ ? userCamera_->Exposure : 1.0f;
	pushConstants.toneMapParams.y = static_cast<float>(constantValue_.toneMap());
	pushConstants.debugParams.x = constantValue_.debugChannel();

	VkRenderPassBeginInfo beginInfo = vks::initializers::renderPassBeginInfo();
	beginInfo.renderPass = mainPass_.renderPass;
	beginInfo.framebuffer = outputFramebuffer;
	beginInfo.renderArea.offset = { 0, 0 };
	beginInfo.renderArea.extent = { passWidth, passHeight };
	beginInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
	beginInfo.pClearValues = clearValues.data();

	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "SMAA.Final");
	vkCmdBeginRenderPass(cmd, &beginInfo, VK_SUBPASS_CONTENTS_INLINE);
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	vkCmdSetScissor(cmd, 0, 1, &scissor);

	VkPipeline finalPipeline = smaaPass_.neighborhoodPipeline;
	VkDescriptorSet finalDescriptorSet = smaaPass_.neighborhoodDescriptorSet;
	const int shadowCascadeDebug = getShadowMapDebugCascadeIndex(constantValue_.debugChannel());
	if (shadowCascadeDebug >= 0 && shadowCascadeDebug < SHADOW_CASCADE_MAX) {
		finalPipeline = smaaPass_.debugDisplayPipeline;
		if (constantValue_.shadowMode() == SHADOW_MODE_VSM) finalDescriptorSet = smaaPass_.debugShadowMomentsDescriptorSets[shadowCascadeDebug];
		else finalDescriptorSet = smaaPass_.debugShadowDepthDescriptorSets[shadowCascadeDebug];
	}
	else if (constantValue_.debugChannel() == DEBUG_SMAA_SCENE) {
		finalPipeline = smaaPass_.debugDisplayPipeline;
		finalDescriptorSet = smaaPass_.debugSceneDescriptorSet;
	} 
	else if (constantValue_.debugChannel() == DEBUG_SMAA_EDGE) {
		finalPipeline = smaaPass_.debugDisplayPipeline;
		finalDescriptorSet = smaaPass_.debugEdgeDescriptorSet;
	} 
	else if (constantValue_.debugChannel() == DEBUG_SMAA_BLEND) {
		finalPipeline = smaaPass_.debugDisplayPipeline;
		finalDescriptorSet = smaaPass_.debugBlendDescriptorSet;
	}
	if (finalPipeline) {
		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, finalPipeline);
		vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, smaaPass_.pipelineLayout, 0, 1, &finalDescriptorSet, 0, nullptr);
		vkCmdPushConstants(cmd, smaaPass_.pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(SmaaPushConstants), &pushConstants);
		vkCmdDraw(cmd, 3, 1, 0, 0);
		if (drawOverlay) drawUI(cmd);
	}
	vkCmdEndRenderPass(cmd);
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordSmaaResolvePassPure(
	VkCommandBuffer cmd,
	uint32_t passWidth,
	uint32_t passHeight,
	bool drawOverlay)
{
	if (!smaaEnabled_ || !smaaPass_.isReady) return;

	const VkViewport viewport = vks::initializers::viewport(static_cast<float>(passWidth), static_cast<float>(passHeight), 0.0f, 1.0f);
	const VkRect2D scissor = vks::initializers::rect2D(passWidth, passHeight, 0, 0);
	SmaaPushConstants pushConstants{};
	pushConstants.framebufferSize = glm::vec4(
		1.0f / static_cast<float>(passWidth),
		1.0f / static_cast<float>(passHeight),
		static_cast<float>(passWidth),
		static_cast<float>(passHeight));
	pushConstants.toneMapParams.x = userCamera_ ? userCamera_->Exposure : 1.0f;
	pushConstants.toneMapParams.y = static_cast<float>(constantValue_.toneMap());
	pushConstants.debugParams.x = constantValue_.debugChannel();

	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "SMAA.Final.Pure");

	VkPipeline finalPipeline = smaaPass_.neighborhoodPipelinePure;
	VkDescriptorSet finalDescriptorSet = smaaPass_.neighborhoodDescriptorSet;
	const int shadowCascadeDebug = getShadowMapDebugCascadeIndex(constantValue_.debugChannel());
	if (shadowCascadeDebug >= 0 && shadowCascadeDebug < SHADOW_CASCADE_MAX) {
		finalPipeline = smaaPass_.debugDisplayPipelinePure;
		if (constantValue_.shadowMode() == SHADOW_MODE_VSM) finalDescriptorSet = smaaPass_.debugShadowMomentsDescriptorSets[shadowCascadeDebug];
		else finalDescriptorSet = smaaPass_.debugShadowDepthDescriptorSets[shadowCascadeDebug];
	}
	else if (constantValue_.debugChannel() == DEBUG_SMAA_SCENE) {
		finalPipeline = smaaPass_.debugDisplayPipelinePure;
		finalDescriptorSet = smaaPass_.debugSceneDescriptorSet;
	} else if (constantValue_.debugChannel() == DEBUG_SMAA_EDGE) {
		finalPipeline = smaaPass_.debugDisplayPipelinePure;
		finalDescriptorSet = smaaPass_.debugEdgeDescriptorSet;
	} else if (constantValue_.debugChannel() == DEBUG_SMAA_BLEND) {
		finalPipeline = smaaPass_.debugDisplayPipelinePure;
		finalDescriptorSet = smaaPass_.debugBlendDescriptorSet;
	}
	if (finalPipeline == VK_NULL_HANDLE) {
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
		return;
	}

	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, finalPipeline);
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	vkCmdSetScissor(cmd, 0, 1, &scissor);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, smaaPass_.pipelineLayout, 0, 1, &finalDescriptorSet, 0, nullptr);
	vkCmdPushConstants(cmd, smaaPass_.pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(SmaaPushConstants), &pushConstants);
	vkCmdDraw(cmd, 3, 1, 0, 0);
	if (drawOverlay) drawUI(cmd);
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordSmaaPasses(
	VkCommandBuffer cmd,
	VkFramebuffer outputFramebuffer,
	uint32_t passWidth,
	uint32_t passHeight,
	bool drawOverlay)
{
	if (!smaaEnabled_ || !smaaPass_.isReady) return;
	if (!smaaPass_.sceneFramebuffer || !smaaPass_.edgeFramebuffer || !smaaPass_.blendFramebuffer) return;

	recordSmaaEdgePass(cmd, passWidth, passHeight);
	recordSmaaBlendPass(cmd, passWidth, passHeight);
	recordSmaaResolvePass(cmd, outputFramebuffer, passWidth, passHeight, drawOverlay);
}
