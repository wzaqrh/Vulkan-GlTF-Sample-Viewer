#include "GpuDrivenResources.h"
#include "GLTFDebugLabelHelper.h"
#include "GLTFShaderManager.h"
#include "SceneManager.h"
#include <algorithm>

namespace
{
void destroyBuffer(vks::Buffer& buffer)
{
	buffer.destroy();
}

bool isValidDescriptor(const VkDescriptorImageInfo& info)
{
	return info.imageView != VK_NULL_HANDLE && info.sampler != VK_NULL_HANDLE;
}

VkDescriptorImageInfo makeSrgbDescriptorInfo(const vks::Texture2D& texture)
{
	VkDescriptorImageInfo info{};
	info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	info.sampler = texture.sampler;
	info.imageView = texture.hasSRGBView() ? texture.sRGBView : texture.view;
	return info;
}

VkDescriptorImageInfo makeLinearDescriptorInfo(const vks::Texture2D& texture)
{
	VkDescriptorImageInfo info{};
	info.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	info.sampler = texture.sampler;
	info.imageView = texture.view ? texture.view : texture.sRGBView;
	return info;
}

ShaderMacros buildGpuDrivenMacros(const ShaderMacros& baseMacros)
{
	ShaderMacros macros = baseMacros;
	macros.set("GDR_INDIRECT", 1);
	return macros;
}

uint32_t getQueueInstanceOffsetForFrame(const GpuDrivenResources::FrameData& frame, GpuDrivenDrawQueue queue)
{
	switch (queue) {
	case GpuDrivenDrawQueue::Opaque:
		return 0u;
	case GpuDrivenDrawQueue::Cutout:
		return frame.opaqueInstanceCount;
	case GpuDrivenDrawQueue::Transmission:
		return frame.opaqueInstanceCount + frame.cutoutInstanceCount;
	case GpuDrivenDrawQueue::Transparent:
		return frame.opaqueInstanceCount + frame.cutoutInstanceCount + frame.transmissionInstanceCount;
	default:
		return 0u;
	}
}

uint32_t getQueueInstanceCountForFrame(const GpuDrivenResources::FrameData& frame, GpuDrivenDrawQueue queue)
{
	switch (queue) {
	case GpuDrivenDrawQueue::Opaque:
		return frame.opaqueInstanceCount;
	case GpuDrivenDrawQueue::Cutout:
		return frame.cutoutInstanceCount;
	case GpuDrivenDrawQueue::Transmission:
		return frame.transmissionInstanceCount;
	case GpuDrivenDrawQueue::Transparent:
		return frame.transparentInstanceCount;
	default:
		return 0u;
	}
}

float computeInstanceViewDepth(const InstanceGpu& instance, const PrimitiveGpu& primitive, const glm::mat4& viewMatrix)
{
	const glm::vec4 worldCenter = instance.model * glm::vec4(primitive.sphereBounds.x, primitive.sphereBounds.y, primitive.sphereBounds.z, 1.0f);
	const glm::vec4 viewCenter = viewMatrix * worldCenter;
	return -viewCenter.z;
}
}

bool GpuDrivenResources::create(
	VkDevice device,
	vks::VulkanDevice* vulkanDevice,
	VkQueue copyQueue,
	VkDescriptorPool descriptorPool,
	VkRenderPass renderPass,
	VkRenderPass shadowOpaqueRenderPass,
	VkRenderPass shadowCutoutRenderPass,
	VkPipelineCache pipelineCache,
	VkSampleCountFlagBits sampleCount,
	bool fillModeNonSolid,
	const std::array<VkDescriptorSetLayout, 3>& sharedSetLayouts,
	GLTFShaderManager* shaderMgr,
	const ShaderMacros& baseMacros,
	const ConstantValue& constants,
	uint32_t maxTextureCount)
{
	device_ = device;
	vulkanDevice_ = vulkanDevice;
	copyQueue_ = copyQueue;
	maxTextureCount_ = std::max(1u, maxTextureCount);
	textureDescriptorCount_ = 1;
	shaderMgr_ = shaderMgr;
	baseMacros_ = baseMacros;
	constants_ = constants;
	pipelineCache_ = pipelineCache;
	sampleCount_ = sampleCount;
	fillModeNonSolid_ = fillModeNonSolid;
	sharedSetLayouts_ = sharedSetLayouts;
	defaultGraphicsRenderPass_ = renderPass;
	pipelineCacheStats_ = {};

	if (!device_ || !vulkanDevice_ || !copyQueue_ || !shaderMgr_ || !renderPass) return false;
	if (!createFallbackTexture()) return false;
	if (!createDescriptorSetLayouts(maxTextureCount_)) return false;
	if (!allocateDescriptorSets(descriptorPool)) return false;
	for (uint32_t frameIndex = 0; frameIndex < kMaxFramesInFlight; ++frameIndex) {
		if (!createOrResizePerFrameBuffers(vulkanDevice_, frameIndex, 1u, 1u, 1u, 1u)) return false;
	}
	if (!createPipelines(shaderMgr, baseMacros, constants, renderPass, shadowOpaqueRenderPass, shadowCutoutRenderPass, pipelineCache, sampleCount, fillModeNonSolid, sharedSetLayouts)) return false;
	return true;
}

void GpuDrivenResources::destroy(VkDevice device, VkDescriptorPool descriptorPool)
{
	(void)descriptorPool;
	for (uint32_t frameIndex = 0; frameIndex < kMaxFramesInFlight; ++frameIndex) {
		destroyFrameBuffers(frameIndex);
	}
	destroyBuffer(materialArrayBuffer_);
	destroyBuffer(primitiveArrayBuffer_);
	materialCapacity_ = 0;
	primitiveCapacity_ = 0;
	primitiveArrayCpu_.clear();
	textureSrgbImageInfos_.clear();
	textureLinearImageInfos_.clear();
	destroyFallbackTexture();

	vkSafeDestroyPipeline(device, computePipeline_);
	vkSafeDestroyPipelineLayout(device, computePipelineLayout_);
	for (auto& entry : graphicsPipelinesByRenderPass_) {
		GraphicsPipelineSet& pipelines = entry.second;
		vkSafeDestroyPipeline(device, pipelines.solid);
		vkSafeDestroyPipeline(device, pipelines.wireframe);
		vkSafeDestroyPipeline(device, pipelines.solidLinear);
		vkSafeDestroyPipeline(device, pipelines.wireframeLinear);
		vkSafeDestroyPipeline(device, pipelines.cutout);
		vkSafeDestroyPipeline(device, pipelines.cutoutLinear);
		vkSafeDestroyPipeline(device, pipelines.transparent);
		vkSafeDestroyPipeline(device, pipelines.transparentLinear);
	}
	graphicsPipelinesByRenderPass_.clear();
	vkSafeDestroyPipeline(device, shadowGraphicsPipeline_);
	vkSafeDestroyPipeline(device, shadowCutoutGraphicsPipeline_);
	vkSafeDestroyPipelineLayout(device, graphicsPipelineLayout_);
	vkSafeDestroyDescriptorSetLayout(device, graphicsDescriptorSetLayout_);
	vkSafeDestroyDescriptorSetLayout(device, computeDescriptorSetLayout_);

	device_ = VK_NULL_HANDLE;
	vulkanDevice_ = nullptr;
	copyQueue_ = VK_NULL_HANDLE;
	shaderMgr_ = nullptr;
	pipelineCache_ = VK_NULL_HANDLE;
	defaultGraphicsRenderPass_ = VK_NULL_HANDLE;
	sharedSetLayouts_.fill(VK_NULL_HANDLE);
	pipelineCacheStats_ = {};
}

bool GpuDrivenResources::createDescriptorSetLayouts(uint32_t maxTextureCount)
{
	std::vector<VkDescriptorSetLayoutBinding> graphicsBindings = {
		vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_FRAGMENT_BIT, MATERIAL_BINDING),
		vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, GDR_INSTANCE_ARRAY_BINDING),
		vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, GDR_PRIMITIVE_ARRAY_BINDING),
		vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, GDR_TEXTURE_SRGB_ARRAY_BINDING, maxTextureCount),
		vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, GDR_TEXTURE_LINEAR_ARRAY_BINDING, maxTextureCount),
	};
	VkDescriptorSetLayoutBindingFlagsCreateInfo graphicsFlagsInfo{ VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO };
	std::vector<VkDescriptorBindingFlags> graphicsBindingFlags = {
		0,
		0,
		0,
		VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT,
		VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT,
	};
	graphicsFlagsInfo.bindingCount = static_cast<uint32_t>(graphicsBindingFlags.size());
	graphicsFlagsInfo.pBindingFlags = graphicsBindingFlags.data();
	VkDescriptorSetLayoutCreateInfo graphicsLayoutCI = vks::initializers::descriptorSetLayoutCreateInfo(graphicsBindings.data(), static_cast<uint32_t>(graphicsBindings.size()));
	graphicsLayoutCI.pNext = &graphicsFlagsInfo;
	VK_CHECK_RESULT(vkCreateDescriptorSetLayout(device_, &graphicsLayoutCI, nullptr, &graphicsDescriptorSetLayout_));

	std::vector<VkDescriptorSetLayoutBinding> computeBindings = {
		vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_COMPUTE_BIT, GDR_PRIMITIVE_ARRAY_BINDING),
		vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_COMPUTE_BIT, GDR_INSTANCE_ARRAY_BINDING),
		vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_COMPUTE_BIT, GDR_INDIRECT_CMD_BINDING),
		vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_COMPUTE_BIT, GDR_DRAW_COUNT_BINDING),
	};
	VkDescriptorSetLayoutCreateInfo computeLayoutCI = vks::initializers::descriptorSetLayoutCreateInfo(computeBindings.data(), static_cast<uint32_t>(computeBindings.size()));
	VK_CHECK_RESULT(vkCreateDescriptorSetLayout(device_, &computeLayoutCI, nullptr, &computeDescriptorSetLayout_));
	return true;
}

bool GpuDrivenResources::allocateDescriptorSets(VkDescriptorPool descriptorPool)
{
	std::array<VkDescriptorSetLayout, kMaxFramesInFlight> graphicsLayouts{};
	graphicsLayouts.fill(graphicsDescriptorSetLayout_);
	std::array<VkDescriptorSetLayout, kMaxFramesInFlight> computeLayouts{};
	computeLayouts.fill(computeDescriptorSetLayout_);
	std::array<uint32_t, kMaxFramesInFlight> variableCounts{};
	variableCounts.fill(maxTextureCount_);

	VkDescriptorSetVariableDescriptorCountAllocateInfo variableInfo{ VK_STRUCTURE_TYPE_DESCRIPTOR_SET_VARIABLE_DESCRIPTOR_COUNT_ALLOCATE_INFO };
	variableInfo.descriptorSetCount = kMaxFramesInFlight;
	variableInfo.pDescriptorCounts = variableCounts.data();

	VkDescriptorSetAllocateInfo graphicsAllocInfo = vks::initializers::descriptorSetAllocateInfo(
		descriptorPool,
		graphicsLayouts.data(),
		static_cast<uint32_t>(graphicsLayouts.size()));
	graphicsAllocInfo.pNext = &variableInfo;
	std::array<VkDescriptorSet, kMaxFramesInFlight> graphicsSets{};
	VK_CHECK_RESULT(vkAllocateDescriptorSets(device_, &graphicsAllocInfo, graphicsSets.data()));

	VkDescriptorSetAllocateInfo computeAllocInfo = vks::initializers::descriptorSetAllocateInfo(
		descriptorPool,
		computeLayouts.data(),
		static_cast<uint32_t>(computeLayouts.size()));
	std::array<VkDescriptorSet, kMaxFramesInFlight> computeMainSets{};
	VK_CHECK_RESULT(vkAllocateDescriptorSets(device_, &computeAllocInfo, computeMainSets.data()));
	std::array<VkDescriptorSet, kMaxFramesInFlight> computeShadowOpaqueSets{};
	VK_CHECK_RESULT(vkAllocateDescriptorSets(device_, &computeAllocInfo, computeShadowOpaqueSets.data()));
	std::array<VkDescriptorSet, kMaxFramesInFlight> computeShadowCutoutSets{};
	VK_CHECK_RESULT(vkAllocateDescriptorSets(device_, &computeAllocInfo, computeShadowCutoutSets.data()));

	for (uint32_t frameIndex = 0; frameIndex < kMaxFramesInFlight; ++frameIndex) {
		frames_[frameIndex].graphicsDescriptorSet = graphicsSets[frameIndex];
		frames_[frameIndex].computeDescriptorSetMain = computeMainSets[frameIndex];
		frames_[frameIndex].computeDescriptorSetShadowOpaque = computeShadowOpaqueSets[frameIndex];
		frames_[frameIndex].computeDescriptorSetShadowCutout = computeShadowCutoutSets[frameIndex];
	}
	return true;
}

bool GpuDrivenResources::createPipelines(
	GLTFShaderManager* shaderMgr,
	const ShaderMacros& baseMacros,
	const ConstantValue& constants,
	VkRenderPass renderPass,
	VkRenderPass shadowOpaqueRenderPass,
	VkRenderPass shadowCutoutRenderPass,
	VkPipelineCache pipelineCache,
	VkSampleCountFlagBits sampleCount,
	bool fillModeNonSolid,
	const std::array<VkDescriptorSetLayout, 3>& sharedSetLayouts)
{
	shaderMgr_ = shaderMgr;
	baseMacros_ = baseMacros;
	constants_ = constants;
	pipelineCache_ = pipelineCache;
	sampleCount_ = sampleCount;
	fillModeNonSolid_ = fillModeNonSolid;
	sharedSetLayouts_ = sharedSetLayouts;
	defaultGraphicsRenderPass_ = renderPass;

	std::array<VkDescriptorSetLayout, 4> graphicsSetLayouts = {
		sharedSetLayouts[0],
		sharedSetLayouts[1],
		sharedSetLayouts[2],
		graphicsDescriptorSetLayout_,
	};
	VkPipelineLayoutCreateInfo graphicsLayoutCI = vks::initializers::pipelineLayoutCreateInfo(
		graphicsSetLayouts.data(),
		static_cast<uint32_t>(graphicsSetLayouts.size()));
	VkPushConstantRange graphicsPushRange = vks::initializers::pushConstantRange(
		VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
		sizeof(PushConsts),
		0);
	graphicsLayoutCI.pushConstantRangeCount = 1;
	graphicsLayoutCI.pPushConstantRanges = &graphicsPushRange;
	VK_CHECK_RESULT(vkCreatePipelineLayout(device_, &graphicsLayoutCI, nullptr, &graphicsPipelineLayout_));

	VkPipelineLayoutCreateInfo computeLayoutCI = vks::initializers::pipelineLayoutCreateInfo(&computeDescriptorSetLayout_, 1);
	VkPushConstantRange computePushRange = vks::initializers::pushConstantRange(
		VK_SHADER_STAGE_COMPUTE_BIT,
		sizeof(GpuCullPushConstants),
		0);
	computeLayoutCI.pushConstantRangeCount = 1;
	computeLayoutCI.pPushConstantRanges = &computePushRange;
	VK_CHECK_RESULT(vkCreatePipelineLayout(device_, &computeLayoutCI, nullptr, &computePipelineLayout_));

	if (!ensureGraphicsPipelines(renderPass)) return false;

	if (shadowOpaqueRenderPass && shadowCutoutRenderPass) {
		ShaderMacros macros = buildGpuDrivenMacros(baseMacros_);
		VkPipelineShaderStageCreateInfo shadowVertStage = shaderMgr_->loadShaderStage("shadow_gdr.vert", macros);

		VkPipelineVertexInputStateCreateInfo vertexInputStateCI = vks::initializers::pipelineVertexInputStateCreateInfo();
		VkPipelineInputAssemblyStateCreateInfo inputAssemblyStateCI = vks::initializers::pipelineInputAssemblyStateCreateInfo(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, 0, VK_FALSE);
		VkPipelineRasterizationStateCreateInfo rasterizationStateCI = vks::initializers::pipelineRasterizationStateCreateInfo(VK_POLYGON_MODE_FILL, VK_CULL_MODE_BACK_BIT, VK_FRONT_FACE_COUNTER_CLOCKWISE, 0);
		VkPipelineColorBlendAttachmentState blendAttachmentStateCI = vks::initializers::pipelineColorBlendAttachmentState(0xf, VK_FALSE);
		VkPipelineColorBlendStateCreateInfo colorBlendStateCI = vks::initializers::pipelineColorBlendStateCreateInfo(1, &blendAttachmentStateCI);
		VkPipelineDepthStencilStateCreateInfo depthStencilStateCI = vks::initializers::pipelineDepthStencilStateCreateInfo(VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS_OR_EQUAL);
		VkPipelineViewportStateCreateInfo viewportStateCI = vks::initializers::pipelineViewportStateCreateInfo(1, 1, 0);
		VkPipelineMultisampleStateCreateInfo multisampleStateCI = vks::initializers::pipelineMultisampleStateCreateInfo(VK_SAMPLE_COUNT_1_BIT, 0);
		const std::vector<VkDynamicState> dynamicStateEnables = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
		VkPipelineDynamicStateCreateInfo dynamicStateCI = vks::initializers::pipelineDynamicStateCreateInfo(dynamicStateEnables.data(), static_cast<uint32_t>(dynamicStateEnables.size()), 0);

		VkGraphicsPipelineCreateInfo shadowPipelineCI = vks::initializers::pipelineCreateInfo(graphicsPipelineLayout_, shadowOpaqueRenderPass, 0);
		shadowPipelineCI.pVertexInputState = &vertexInputStateCI;
		shadowPipelineCI.pInputAssemblyState = &inputAssemblyStateCI;
		shadowPipelineCI.pRasterizationState = &rasterizationStateCI;
		shadowPipelineCI.pColorBlendState = &colorBlendStateCI;
		shadowPipelineCI.pMultisampleState = &multisampleStateCI;
		shadowPipelineCI.pViewportState = &viewportStateCI;
		shadowPipelineCI.pDepthStencilState = &depthStencilStateCI;
		shadowPipelineCI.pDynamicState = &dynamicStateCI;

		auto createShadowPipeline = [&](VkRenderPass shadowRenderPass, const char* fragmentShaderName, VkPipeline& outPipeline) -> bool {
			VkPipelineShaderStageCreateInfo fragStage = shaderMgr_->loadShaderStage(fragmentShaderName, macros);
			std::array<VkPipelineShaderStageCreateInfo, 2> shadowStages = { shadowVertStage, fragStage };
			shadowPipelineCI.renderPass = shadowRenderPass;
			shadowPipelineCI.stageCount = static_cast<uint32_t>(shadowStages.size());
			shadowPipelineCI.pStages = shadowStages.data();
			rasterizationStateCI.polygonMode = VK_POLYGON_MODE_FILL;
			return vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &shadowPipelineCI, nullptr, &outPipeline) == VK_SUCCESS;
		};

		if (!createShadowPipeline(shadowOpaqueRenderPass, "shadow_caster.frag", shadowGraphicsPipeline_)) return false;
		++pipelineCacheStats_.shadowCreate;
		if (!createShadowPipeline(shadowCutoutRenderPass, "shadow_gdr_cutout.frag", shadowCutoutGraphicsPipeline_)) return false;
		++pipelineCacheStats_.shadowCreate;
	}


	ShaderMacros macros = buildGpuDrivenMacros(baseMacros_);
	VkPipelineShaderStageCreateInfo computeStage = shaderMgr_->loadShaderStage("gdr_cull.comp", macros);
	VkComputePipelineCreateInfo computeCI{ VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO };
	computeCI.layout = computePipelineLayout_;
	computeCI.stage = computeStage;
	VK_CHECK_RESULT(vkCreateComputePipelines(device_, pipelineCache_, 1, &computeCI, nullptr, &computePipeline_));
	return true;
}

bool GpuDrivenResources::createGraphicsPipelinesForRenderPass(VkRenderPass renderPass, GraphicsPipelineSet& outPipelines)
{
	if (!shaderMgr_ || renderPass == VK_NULL_HANDLE || graphicsPipelineLayout_ == VK_NULL_HANDLE) return false;

	ShaderMacros macros = buildGpuDrivenMacros(baseMacros_);
	VkPipelineShaderStageCreateInfo vertStage = shaderMgr_->loadShaderStage("gltf_gdr.vert", macros);
	VkPipelineShaderStageCreateInfo fragStage = shaderMgr_->loadShaderStage("gltf2.frag", macros);
	std::array<VkPipelineShaderStageCreateInfo, 2> graphicsStages = { vertStage, fragStage };

	std::vector<VkSpecializationMapEntry> entries;
	entries.reserve(ConstantValue::kCount);
	for (size_t constantId = 0; constantId < ConstantValue::kCount; ++constantId) {
		entries.push_back(vks::initializers::specializationMapEntry(
			static_cast<uint32_t>(constantId),
			static_cast<uint32_t>(sizeof(int) * constantId),
			sizeof(int)));
	}

	VkPipelineVertexInputStateCreateInfo vertexInputStateCI = vks::initializers::pipelineVertexInputStateCreateInfo();
	VkPipelineInputAssemblyStateCreateInfo inputAssemblyStateCI = vks::initializers::pipelineInputAssemblyStateCreateInfo(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, 0, VK_FALSE);
	VkPipelineRasterizationStateCreateInfo rasterizationStateCI = vks::initializers::pipelineRasterizationStateCreateInfo(VK_POLYGON_MODE_FILL, VK_CULL_MODE_BACK_BIT, VK_FRONT_FACE_COUNTER_CLOCKWISE, 0);
	VkPipelineColorBlendAttachmentState blendAttachmentStateCI = vks::initializers::pipelineColorBlendAttachmentState(0xf, VK_FALSE);
	VkPipelineColorBlendStateCreateInfo colorBlendStateCI = vks::initializers::pipelineColorBlendStateCreateInfo(1, &blendAttachmentStateCI);
	VkPipelineDepthStencilStateCreateInfo depthStencilStateCI = vks::initializers::pipelineDepthStencilStateCreateInfo(VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS_OR_EQUAL);
	VkPipelineViewportStateCreateInfo viewportStateCI = vks::initializers::pipelineViewportStateCreateInfo(1, 1, 0);
	VkPipelineMultisampleStateCreateInfo multisampleStateCI = vks::initializers::pipelineMultisampleStateCreateInfo(sampleCount_, 0);
	const std::vector<VkDynamicState> dynamicStateEnables = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
	VkPipelineDynamicStateCreateInfo dynamicStateCI = vks::initializers::pipelineDynamicStateCreateInfo(dynamicStateEnables.data(), static_cast<uint32_t>(dynamicStateEnables.size()), 0);

	VkGraphicsPipelineCreateInfo graphicsPipelineCI = vks::initializers::pipelineCreateInfo(graphicsPipelineLayout_, renderPass, 0);
	graphicsPipelineCI.pVertexInputState = &vertexInputStateCI;
	graphicsPipelineCI.pInputAssemblyState = &inputAssemblyStateCI;
	graphicsPipelineCI.pRasterizationState = &rasterizationStateCI;
	graphicsPipelineCI.pColorBlendState = &colorBlendStateCI;
	graphicsPipelineCI.pMultisampleState = &multisampleStateCI;
	graphicsPipelineCI.pViewportState = &viewportStateCI;
	graphicsPipelineCI.pDepthStencilState = &depthStencilStateCI;
	graphicsPipelineCI.pDynamicState = &dynamicStateCI;
	graphicsPipelineCI.stageCount = static_cast<uint32_t>(graphicsStages.size());
	graphicsPipelineCI.pStages = graphicsStages.data();

	auto destroyPipelinesOnError = [&]() {
		vkSafeDestroyPipeline(device_, outPipelines.solid);
		vkSafeDestroyPipeline(device_, outPipelines.wireframe);
		vkSafeDestroyPipeline(device_, outPipelines.solidLinear);
		vkSafeDestroyPipeline(device_, outPipelines.wireframeLinear);
		vkSafeDestroyPipeline(device_, outPipelines.cutout);
		vkSafeDestroyPipeline(device_, outPipelines.cutoutLinear);
		vkSafeDestroyPipeline(device_, outPipelines.transparent);
		vkSafeDestroyPipeline(device_, outPipelines.transparentLinear);
	};

	auto createGraphicsForConstants = [&](const ConstantValue& pipelineConstants, VkPipeline& outSolid, VkPipeline& outWireframe) -> bool {
		VkSpecializationInfo specInfo = vks::initializers::specializationInfo(entries, pipelineConstants.byteSize(), pipelineConstants.data());
		graphicsStages[1].pSpecializationInfo = &specInfo;

		rasterizationStateCI.polygonMode = VK_POLYGON_MODE_FILL;
		if (vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &graphicsPipelineCI, nullptr, &outSolid) != VK_SUCCESS) return false;
		if (fillModeNonSolid_) {
			rasterizationStateCI.polygonMode = VK_POLYGON_MODE_LINE;
			if (vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &graphicsPipelineCI, nullptr, &outWireframe) != VK_SUCCESS) return false;
		}
		return true;
	};

	if (!createGraphicsForConstants(constants_, outPipelines.solid, outPipelines.wireframe)) {
		destroyPipelinesOnError();
		return false;
	}

	ConstantValue linearConstants = constants_;
	linearConstants.toneMap() = TONEMAP_LINEAR;
	if (!createGraphicsForConstants(linearConstants, outPipelines.solidLinear, outPipelines.wireframeLinear)) {
		destroyPipelinesOnError();
		return false;
	}

	blendAttachmentStateCI.blendEnable = VK_FALSE;
	depthStencilStateCI.depthWriteEnable = VK_TRUE;
	VkSpecializationInfo cutoutSpecInfo = vks::initializers::specializationInfo(entries, constants_.byteSize(), constants_.data());
	graphicsStages[1].pSpecializationInfo = &cutoutSpecInfo;
	rasterizationStateCI.polygonMode = VK_POLYGON_MODE_FILL;
	if (vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &graphicsPipelineCI, nullptr, &outPipelines.cutout) != VK_SUCCESS) {
		destroyPipelinesOnError();
		return false;
	}

	VkSpecializationInfo cutoutLinearSpecInfo = vks::initializers::specializationInfo(entries, linearConstants.byteSize(), linearConstants.data());
	graphicsStages[1].pSpecializationInfo = &cutoutLinearSpecInfo;
	if (vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &graphicsPipelineCI, nullptr, &outPipelines.cutoutLinear) != VK_SUCCESS) {
		destroyPipelinesOnError();
		return false;
	}

	blendAttachmentStateCI.blendEnable = VK_TRUE;
	blendAttachmentStateCI.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
	blendAttachmentStateCI.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	blendAttachmentStateCI.colorBlendOp = VK_BLEND_OP_ADD;
	blendAttachmentStateCI.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
	blendAttachmentStateCI.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	blendAttachmentStateCI.alphaBlendOp = VK_BLEND_OP_ADD;
	depthStencilStateCI.depthWriteEnable = VK_FALSE;

	VkSpecializationInfo specInfo = vks::initializers::specializationInfo(entries, constants_.byteSize(), constants_.data());
	graphicsStages[1].pSpecializationInfo = &specInfo;
	rasterizationStateCI.polygonMode = VK_POLYGON_MODE_FILL;
	if (vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &graphicsPipelineCI, nullptr, &outPipelines.transparent) != VK_SUCCESS) {
		destroyPipelinesOnError();
		return false;
	}

	VkSpecializationInfo linearSpecInfo = vks::initializers::specializationInfo(entries, linearConstants.byteSize(), linearConstants.data());
	graphicsStages[1].pSpecializationInfo = &linearSpecInfo;
	if (vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &graphicsPipelineCI, nullptr, &outPipelines.transparentLinear) != VK_SUCCESS) {
		destroyPipelinesOnError();
		return false;
	}

	return true;
}

bool GpuDrivenResources::ensureGraphicsPipelines(VkRenderPass renderPass)
{
	if (renderPass == VK_NULL_HANDLE) return false;
	const uint64_t key = uint64_t(renderPass);
	if (graphicsPipelinesByRenderPass_.find(key) != graphicsPipelinesByRenderPass_.end()) {
		++pipelineCacheStats_.graphicsHit;
		pipelineCacheStats_.graphicsLive = static_cast<uint32_t>(graphicsPipelinesByRenderPass_.size());
		return true;
	}

	++pipelineCacheStats_.graphicsMiss;
	GraphicsPipelineSet pipelines{};
	if (!createGraphicsPipelinesForRenderPass(renderPass, pipelines)) return false;
	graphicsPipelinesByRenderPass_.emplace(key, pipelines);
	++pipelineCacheStats_.graphicsCreate;
	pipelineCacheStats_.graphicsLive = static_cast<uint32_t>(graphicsPipelinesByRenderPass_.size());
	if (defaultGraphicsRenderPass_ == VK_NULL_HANDLE) defaultGraphicsRenderPass_ = renderPass;
	return true;
}

bool GpuDrivenResources::createOrResizeStaticBuffers(vks::VulkanDevice* vulkanDevice, size_t materialCount, size_t primitiveCount)
{
	const size_t safeMaterialCount = std::max<size_t>(1, materialCount);
	const size_t safePrimitiveCount = std::max<size_t>(1, primitiveCount);

	if (materialCapacity_ < safeMaterialCount || !materialArrayBuffer_.buffer) {
		destroyBuffer(materialArrayBuffer_);
		materialCapacity_ = safeMaterialCount;
		VK_CHECK_RESULT(vulkanDevice->createBuffer(
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			&materialArrayBuffer_,
			materialCapacity_ * sizeof(PbrMaterialUniforms)));
		VK_CHECK_RESULT(materialArrayBuffer_.map());
	}

	if (primitiveCapacity_ < safePrimitiveCount || !primitiveArrayBuffer_.buffer) {
		destroyBuffer(primitiveArrayBuffer_);
		primitiveCapacity_ = safePrimitiveCount;
		VK_CHECK_RESULT(vulkanDevice->createBuffer(
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			&primitiveArrayBuffer_,
			primitiveCapacity_ * sizeof(PrimitiveGpu)));
		VK_CHECK_RESULT(primitiveArrayBuffer_.map());
	}
	return true;
}

bool GpuDrivenResources::createOrResizePerFrameBuffers(vks::VulkanDevice* vulkanDevice, uint32_t frameIndex, size_t totalInstanceCount, size_t mainDrawCount, size_t shadowOpaqueDrawCount, size_t shadowCutoutDrawCount)
{
	if (frameIndex >= kMaxFramesInFlight) return false;
	FrameData& frame = frames_[frameIndex];
	const VkDeviceSize instanceBytes = static_cast<VkDeviceSize>(std::max<size_t>(1, totalInstanceCount) * sizeof(InstanceGpu));
	const VkDeviceSize mainIndirectBytes = static_cast<VkDeviceSize>(std::max<size_t>(1, mainDrawCount) * sizeof(VkDrawIndirectCommand));
	const VkDeviceSize shadowOpaqueIndirectBytes = static_cast<VkDeviceSize>(std::max<size_t>(1, shadowOpaqueDrawCount) * sizeof(VkDrawIndirectCommand));
	const VkDeviceSize shadowCutoutIndirectBytes = static_cast<VkDeviceSize>(std::max<size_t>(1, shadowCutoutDrawCount) * sizeof(VkDrawIndirectCommand));
	const VkDeviceSize drawCountBytes = static_cast<VkDeviceSize>(sizeof(uint32_t));

	if (!frame.instanceArrayBuffer.buffer || frame.instanceArrayBuffer.size < instanceBytes) {
		destroyBuffer(frame.instanceArrayBuffer);
		VK_CHECK_RESULT(vulkanDevice->createBuffer(
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			&frame.instanceArrayBuffer,
			instanceBytes));
		VK_CHECK_RESULT(frame.instanceArrayBuffer.map());
	}

	if (!frame.mainIndirectCmdBuffer.buffer || frame.mainIndirectCmdBuffer.size < mainIndirectBytes) {
		destroyBuffer(frame.mainIndirectCmdBuffer);
		VK_CHECK_RESULT(vulkanDevice->createBuffer(
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			&frame.mainIndirectCmdBuffer,
			mainIndirectBytes));
		VK_CHECK_RESULT(frame.mainIndirectCmdBuffer.map());
	}

	if (!frame.mainDrawCountBuffer.buffer || frame.mainDrawCountBuffer.size < drawCountBytes) {
		destroyBuffer(frame.mainDrawCountBuffer);
		VK_CHECK_RESULT(vulkanDevice->createBuffer(
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			&frame.mainDrawCountBuffer,
			drawCountBytes));
		VK_CHECK_RESULT(frame.mainDrawCountBuffer.map());
	}

	if (!frame.shadowOpaqueIndirectCmdBuffer.buffer || frame.shadowOpaqueIndirectCmdBuffer.size < shadowOpaqueIndirectBytes) {
		destroyBuffer(frame.shadowOpaqueIndirectCmdBuffer);
		VK_CHECK_RESULT(vulkanDevice->createBuffer(
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			&frame.shadowOpaqueIndirectCmdBuffer,
			shadowOpaqueIndirectBytes));
		VK_CHECK_RESULT(frame.shadowOpaqueIndirectCmdBuffer.map());
	}

	if (!frame.shadowOpaqueDrawCountBuffer.buffer || frame.shadowOpaqueDrawCountBuffer.size < drawCountBytes) {
		destroyBuffer(frame.shadowOpaqueDrawCountBuffer);
		VK_CHECK_RESULT(vulkanDevice->createBuffer(
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			&frame.shadowOpaqueDrawCountBuffer,
			drawCountBytes));
		VK_CHECK_RESULT(frame.shadowOpaqueDrawCountBuffer.map());
	}

	if (!frame.shadowCutoutIndirectCmdBuffer.buffer || frame.shadowCutoutIndirectCmdBuffer.size < shadowCutoutIndirectBytes) {
		destroyBuffer(frame.shadowCutoutIndirectCmdBuffer);
		VK_CHECK_RESULT(vulkanDevice->createBuffer(
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			&frame.shadowCutoutIndirectCmdBuffer,
			shadowCutoutIndirectBytes));
		VK_CHECK_RESULT(frame.shadowCutoutIndirectCmdBuffer.map());
	}

	if (!frame.shadowCutoutDrawCountBuffer.buffer || frame.shadowCutoutDrawCountBuffer.size < drawCountBytes) {
		destroyBuffer(frame.shadowCutoutDrawCountBuffer);
		VK_CHECK_RESULT(vulkanDevice->createBuffer(
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			&frame.shadowCutoutDrawCountBuffer,
			drawCountBytes));
		VK_CHECK_RESULT(frame.shadowCutoutDrawCountBuffer.map());
	}
	return true;
}

void GpuDrivenResources::destroyFrameBuffers(uint32_t frameIndex)
{
	if (frameIndex >= kMaxFramesInFlight) return;
	FrameData& frame = frames_[frameIndex];
	destroyBuffer(frame.instanceArrayBuffer);
	destroyBuffer(frame.mainIndirectCmdBuffer);
	destroyBuffer(frame.mainDrawCountBuffer);
	destroyBuffer(frame.shadowOpaqueIndirectCmdBuffer);
	destroyBuffer(frame.shadowOpaqueDrawCountBuffer);
	destroyBuffer(frame.shadowCutoutIndirectCmdBuffer);
	destroyBuffer(frame.shadowCutoutDrawCountBuffer);
	frame.graphicsDescriptorSet = VK_NULL_HANDLE;
	frame.computeDescriptorSetMain = VK_NULL_HANDLE;
	frame.computeDescriptorSetShadowOpaque = VK_NULL_HANDLE;
	frame.computeDescriptorSetShadowCutout = VK_NULL_HANDLE;
	frame.instanceCount = 0;
	frame.opaqueInstanceCount = 0;
	frame.cutoutInstanceCount = 0;
	frame.transmissionInstanceCount = 0;
	frame.transparentInstanceCount = 0;
	frame.shadowOpaqueInstanceOffset = 0;
	frame.shadowOpaqueInstanceCount = 0;
	frame.shadowCutoutInstanceOffset = 0;
	frame.shadowCutoutInstanceCount = 0;
}

void GpuDrivenResources::uploadMaterialArray(SceneManager& sceneManager)
{
	std::vector<PbrMaterialUniforms> materials;
	const auto& materialArray = sceneManager.materialArray().materials();
	if (materialArray.empty()) {
		materials.resize(1);
		materials[0] = PbrMaterialUniforms{};
	} else {
		materials.resize(materialArray.size());
		for (size_t i = 0; i < materialArray.size(); ++i) {
			materials[i] = materialArray[i].properties.params;
		}
	}
	materialArrayBuffer_.copyTo(materials.data(), static_cast<VkDeviceSize>(materials.size() * sizeof(PbrMaterialUniforms)));
}

void GpuDrivenResources::uploadPrimitiveArray()
{
	if (primitiveArrayCpu_.empty()) {
		PrimitiveGpu dummy{};
		primitiveArrayBuffer_.copyTo(&dummy, sizeof(dummy));
		return;
	}
	primitiveArrayBuffer_.copyTo(primitiveArrayCpu_.data(), static_cast<VkDeviceSize>(primitiveArrayCpu_.size() * sizeof(PrimitiveGpu)));
}

void GpuDrivenResources::updateDescriptorSets(SceneManager& sceneManager)
{
	const auto& textures = sceneManager.textureArray().textures();
	textureDescriptorCount_ = static_cast<uint32_t>(std::clamp<size_t>(std::max<size_t>(1, textures.size()), 1, maxTextureCount_));

	textureSrgbImageInfos_.assign(textureDescriptorCount_, VkDescriptorImageInfo{});
	textureLinearImageInfos_.assign(textureDescriptorCount_, VkDescriptorImageInfo{});

	VkDescriptorImageInfo fallbackSrgb = makeSrgbDescriptorInfo(fallbackTexture_);
	VkDescriptorImageInfo fallbackLinear = makeLinearDescriptorInfo(fallbackTexture_);

	for (const auto& texture : textures) {
		const VkDescriptorImageInfo srgbInfo = makeSrgbDescriptorInfo(texture);
		if (!isValidDescriptor(fallbackSrgb) && isValidDescriptor(srgbInfo)) fallbackSrgb = srgbInfo;

		const VkDescriptorImageInfo linearInfo = makeLinearDescriptorInfo(texture);
		if (!isValidDescriptor(fallbackLinear) && isValidDescriptor(linearInfo)) fallbackLinear = linearInfo;

		if (isValidDescriptor(fallbackSrgb) && isValidDescriptor(fallbackLinear)) break;
	}

	if (!isValidDescriptor(fallbackSrgb) && isValidDescriptor(fallbackLinear)) fallbackSrgb = fallbackLinear;
	if (!isValidDescriptor(fallbackLinear) && isValidDescriptor(fallbackSrgb)) fallbackLinear = fallbackSrgb;
	if (!isValidDescriptor(fallbackSrgb) || !isValidDescriptor(fallbackLinear)) return;

	for (uint32_t textureIndex = 0; textureIndex < textureDescriptorCount_; ++textureIndex) {
		if (textureIndex < textures.size()) {
			const VkDescriptorImageInfo srgbInfo = makeSrgbDescriptorInfo(textures[textureIndex]);
			const VkDescriptorImageInfo linearInfo = makeLinearDescriptorInfo(textures[textureIndex]);
			textureSrgbImageInfos_[textureIndex] = isValidDescriptor(srgbInfo) ? srgbInfo : fallbackSrgb;
			textureLinearImageInfos_[textureIndex] = isValidDescriptor(linearInfo) ? linearInfo : fallbackLinear;
			continue;
		}
		else {
			textureSrgbImageInfos_[textureIndex] = fallbackSrgb;
			textureLinearImageInfos_[textureIndex] = fallbackLinear;
		}
	}

	std::vector<VkWriteDescriptorSet> writes;
	writes.reserve(kMaxFramesInFlight * 17);
	for (uint32_t frameIndex = 0; frameIndex < kMaxFramesInFlight; ++frameIndex) {
		FrameData& frame = frames_[frameIndex];
		if (!frame.graphicsDescriptorSet || !frame.computeDescriptorSetMain || !frame.computeDescriptorSetShadowOpaque || !frame.computeDescriptorSetShadowCutout) continue;

		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.graphicsDescriptorSet,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			MATERIAL_BINDING,
			&materialArrayBuffer_.descriptor));

		VkWriteDescriptorSet textureSrgbWrite = vks::initializers::writeDescriptorSet(
			frame.graphicsDescriptorSet,
			VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
			GDR_TEXTURE_SRGB_ARRAY_BINDING,
			textureSrgbImageInfos_.data(),
			textureDescriptorCount_);
		textureSrgbWrite.descriptorCount = textureDescriptorCount_;
		writes.push_back(textureSrgbWrite);

		VkWriteDescriptorSet textureLinearWrite = vks::initializers::writeDescriptorSet(
			frame.graphicsDescriptorSet,
			VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
			GDR_TEXTURE_LINEAR_ARRAY_BINDING,
			textureLinearImageInfos_.data(),
			textureDescriptorCount_);
		textureLinearWrite.descriptorCount = textureDescriptorCount_;
		writes.push_back(textureLinearWrite);

		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.graphicsDescriptorSet,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			GDR_PRIMITIVE_ARRAY_BINDING,
			&primitiveArrayBuffer_.descriptor));
		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.graphicsDescriptorSet,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			GDR_INSTANCE_ARRAY_BINDING,
			&frame.instanceArrayBuffer.descriptor));

		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.computeDescriptorSetMain,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			GDR_PRIMITIVE_ARRAY_BINDING,
			&primitiveArrayBuffer_.descriptor));
		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.computeDescriptorSetMain,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			GDR_INSTANCE_ARRAY_BINDING,
			&frame.instanceArrayBuffer.descriptor));
		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.computeDescriptorSetMain,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			GDR_INDIRECT_CMD_BINDING,
			&frame.mainIndirectCmdBuffer.descriptor));
		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.computeDescriptorSetMain,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			GDR_DRAW_COUNT_BINDING,
			&frame.mainDrawCountBuffer.descriptor));

		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.computeDescriptorSetShadowOpaque,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			GDR_PRIMITIVE_ARRAY_BINDING,
			&primitiveArrayBuffer_.descriptor));
		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.computeDescriptorSetShadowOpaque,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			GDR_INSTANCE_ARRAY_BINDING,
			&frame.instanceArrayBuffer.descriptor));
		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.computeDescriptorSetShadowOpaque,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			GDR_INDIRECT_CMD_BINDING,
			&frame.shadowOpaqueIndirectCmdBuffer.descriptor));
		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.computeDescriptorSetShadowOpaque,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			GDR_DRAW_COUNT_BINDING,
			&frame.shadowOpaqueDrawCountBuffer.descriptor));

		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.computeDescriptorSetShadowCutout,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			GDR_PRIMITIVE_ARRAY_BINDING,
			&primitiveArrayBuffer_.descriptor));
		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.computeDescriptorSetShadowCutout,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			GDR_INSTANCE_ARRAY_BINDING,
			&frame.instanceArrayBuffer.descriptor));
		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.computeDescriptorSetShadowCutout,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			GDR_INDIRECT_CMD_BINDING,
			&frame.shadowCutoutIndirectCmdBuffer.descriptor));
		writes.push_back(vks::initializers::writeDescriptorSet(
			frame.computeDescriptorSetShadowCutout,
			VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
			GDR_DRAW_COUNT_BINDING,
			&frame.shadowCutoutDrawCountBuffer.descriptor));
	}

	if (!writes.empty()) vkUpdateDescriptorSets(device_, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
}

bool GpuDrivenResources::createFallbackTexture()
{
	if (isValidDescriptor(makeSrgbDescriptorInfo(fallbackTexture_)) && isValidDescriptor(makeLinearDescriptorInfo(fallbackTexture_))) return true;
	if (!vulkanDevice_ || !copyQueue_) return false;

	const uint32_t whitePixel = 0xFFFFFFFFu;
	vks::Texture2D::SamplerOption samplerOpt{};
	samplerOpt.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerOpt.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerOpt.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	samplerOpt.magFilter = VK_FILTER_LINEAR;
	samplerOpt.minFilter = VK_FILTER_LINEAR;
	samplerOpt.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;

	fallbackTexture_.fromBuffer(
		(void*)&whitePixel,
		sizeof(whitePixel),
		VK_FORMAT_R8G8B8A8_UNORM,
		1,
		1,
		vulkanDevice_,
		copyQueue_,
		VK_IMAGE_USAGE_SAMPLED_BIT,
		VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
		true,
		samplerOpt,
		false);
	return isValidDescriptor(makeSrgbDescriptorInfo(fallbackTexture_)) && isValidDescriptor(makeLinearDescriptorInfo(fallbackTexture_));
}

void GpuDrivenResources::destroyFallbackTexture()
{
	fallbackTexture_.destroy();
}

bool GpuDrivenResources::rebuildStaticResources(SceneManager& sceneManager, const std::vector<HAnimatedModel>& models)
{
	// GDR ?????? primitive?? Opaque/Transmission/Transparent ?????
	sceneManager.buildPrimitiveGpuArrayAll(models, primitiveArrayCpu_);
	if (!createOrResizeStaticBuffers(vulkanDevice_, sceneManager.materialArray().size(), primitiveArrayCpu_.size())) return false;
	uploadMaterialArray(sceneManager);
	uploadPrimitiveArray();
	updateDescriptorSets(sceneManager);
	return true;
}

void GpuDrivenResources::refreshMaterialArray(SceneManager& sceneManager)
{
	if (!materialArrayBuffer_.buffer) return;
	uploadMaterialArray(sceneManager);
}

bool GpuDrivenResources::updatePerFrameResources(uint32_t frameIndex, SceneManager& sceneManager, const std::vector<HAnimatedModel>& models, const glm::mat4& viewMatrix)
{
	if (frameIndex >= kMaxFramesInFlight) return false;

	std::vector<InstanceGpu> mainInstances;
	uint32_t opaqueCount = 0;
	uint32_t cutoutCount = 0;
	uint32_t transmissionCount = 0;
	uint32_t transparentCount = 0;
	sceneManager.buildInstanceGpuArrayAll(models, mainInstances, &opaqueCount, &cutoutCount, &transmissionCount, &transparentCount);

	if (transmissionCount > 1 && !primitiveArrayCpu_.empty()) {
		const size_t transmissionOffset = size_t(opaqueCount) + size_t(cutoutCount);
		const size_t transmissionEnd = std::min(transmissionOffset + size_t(transmissionCount), mainInstances.size());
		if (transmissionOffset < transmissionEnd) {
			std::stable_sort(mainInstances.begin() + transmissionOffset, mainInstances.begin() + transmissionEnd, [&](const InstanceGpu& lhs, const InstanceGpu& rhs) {
				const PrimitiveGpu& lhsPrimitive = primitiveArrayCpu_[lhs.primitiveIndex];
				const PrimitiveGpu& rhsPrimitive = primitiveArrayCpu_[rhs.primitiveIndex];
				return computeInstanceViewDepth(lhs, lhsPrimitive, viewMatrix) > computeInstanceViewDepth(rhs, rhsPrimitive, viewMatrix);
			});
		}
	}

	if (transparentCount > 1 && !primitiveArrayCpu_.empty()) {
		const size_t transparentOffset = size_t(opaqueCount) + size_t(cutoutCount) + size_t(transmissionCount);
		const size_t transparentEnd = std::min(transparentOffset + size_t(transparentCount), mainInstances.size());
		if (transparentOffset < transparentEnd) {
			std::stable_sort(mainInstances.begin() + transparentOffset, mainInstances.begin() + transparentEnd, [&](const InstanceGpu& lhs, const InstanceGpu& rhs) {
				const PrimitiveGpu& lhsPrimitive = primitiveArrayCpu_[lhs.primitiveIndex];
				const PrimitiveGpu& rhsPrimitive = primitiveArrayCpu_[rhs.primitiveIndex];
				return computeInstanceViewDepth(lhs, lhsPrimitive, viewMatrix) > computeInstanceViewDepth(rhs, rhsPrimitive, viewMatrix);
			});
		}
	}

	std::vector<InstanceGpu> shadowOpaqueInstances;
	sceneManager.buildShadowInstanceGpuArrayOpaque(models, shadowOpaqueInstances);
	std::vector<InstanceGpu> shadowCutoutInstances;
	sceneManager.buildShadowInstanceGpuArrayCutout(models, shadowCutoutInstances);

	std::vector<InstanceGpu> allInstances;
	allInstances.reserve(mainInstances.size() + shadowOpaqueInstances.size() + shadowCutoutInstances.size());
	allInstances.insert(allInstances.end(), mainInstances.begin(), mainInstances.end());
	const uint32_t shadowOpaqueOffset = static_cast<uint32_t>(allInstances.size());
	allInstances.insert(allInstances.end(), shadowOpaqueInstances.begin(), shadowOpaqueInstances.end());
	const uint32_t shadowCutoutOffset = static_cast<uint32_t>(allInstances.size());
	allInstances.insert(allInstances.end(), shadowCutoutInstances.begin(), shadowCutoutInstances.end());

	FrameData& frame = frames_[frameIndex];
	const bool needResize = !frame.instanceArrayBuffer.buffer
		|| frame.instanceArrayBuffer.size < VkDeviceSize(std::max<size_t>(1, allInstances.size()) * sizeof(InstanceGpu))
		|| !frame.mainIndirectCmdBuffer.buffer
		|| frame.mainIndirectCmdBuffer.size < VkDeviceSize(std::max<size_t>(1, mainInstances.size()) * sizeof(VkDrawIndirectCommand))
		|| !frame.mainDrawCountBuffer.buffer
		|| !frame.shadowOpaqueIndirectCmdBuffer.buffer
		|| frame.shadowOpaqueIndirectCmdBuffer.size < VkDeviceSize(std::max<size_t>(1, shadowOpaqueInstances.size()) * sizeof(VkDrawIndirectCommand))
		|| !frame.shadowOpaqueDrawCountBuffer.buffer
		|| !frame.shadowCutoutIndirectCmdBuffer.buffer
		|| frame.shadowCutoutIndirectCmdBuffer.size < VkDeviceSize(std::max<size_t>(1, shadowCutoutInstances.size()) * sizeof(VkDrawIndirectCommand))
		|| !frame.shadowCutoutDrawCountBuffer.buffer;

	if (!createOrResizePerFrameBuffers(vulkanDevice_, frameIndex, allInstances.size(), mainInstances.size(), shadowOpaqueInstances.size(), shadowCutoutInstances.size())) return false;
	if (needResize) updateDescriptorSets(sceneManager);

	frame.instanceCount = static_cast<uint32_t>(mainInstances.size());
	frame.opaqueInstanceCount = opaqueCount;
	frame.cutoutInstanceCount = cutoutCount;
	frame.transmissionInstanceCount = transmissionCount;
	frame.transparentInstanceCount = transparentCount;
	frame.shadowOpaqueInstanceOffset = shadowOpaqueOffset;
	frame.shadowOpaqueInstanceCount = static_cast<uint32_t>(shadowOpaqueInstances.size());
	frame.shadowCutoutInstanceOffset = shadowCutoutOffset;
	frame.shadowCutoutInstanceCount = static_cast<uint32_t>(shadowCutoutInstances.size());
	if (!allInstances.empty()) {
		frame.instanceArrayBuffer.copyTo(allInstances.data(), static_cast<VkDeviceSize>(allInstances.size() * sizeof(InstanceGpu)));
	}
	return true;
}

bool GpuDrivenResources::isReady() const
{
	return !graphicsPipelinesByRenderPass_.empty()
		&& computePipeline_ != VK_NULL_HANDLE
		&& graphicsPipelineLayout_ != VK_NULL_HANDLE
		&& computePipelineLayout_ != VK_NULL_HANDLE
		&& graphicsDescriptorSetLayout_ != VK_NULL_HANDLE
		&& computeDescriptorSetLayout_ != VK_NULL_HANDLE;
}

bool GpuDrivenResources::hasDrawableInstances(uint32_t frameIndex) const
{
	if (frameIndex >= kMaxFramesInFlight) return false;
	return frames_[frameIndex].instanceCount > 0;
}

bool GpuDrivenResources::hasDrawableInstances(uint32_t frameIndex, GpuDrivenDrawQueue queue) const
{
	if (frameIndex >= kMaxFramesInFlight) return false;
	const FrameData& frame = frames_[frameIndex];
	return getQueueInstanceCountForFrame(frame, queue) > 0;
}

uint32_t GpuDrivenResources::getInstanceCount(uint32_t frameIndex) const
{
	if (frameIndex >= kMaxFramesInFlight) return 0;
	return frames_[frameIndex].instanceCount;
}

uint32_t GpuDrivenResources::getQueueInstanceOffset(uint32_t frameIndex, GpuDrivenDrawQueue queue) const
{
	if (frameIndex >= kMaxFramesInFlight) return 0;
	return getQueueInstanceOffsetForFrame(frames_[frameIndex], queue);
}

uint32_t GpuDrivenResources::getQueueInstanceCount(uint32_t frameIndex, GpuDrivenDrawQueue queue) const
{
	if (frameIndex >= kMaxFramesInFlight) return 0;
	return getQueueInstanceCountForFrame(frames_[frameIndex], queue);
}

uint32_t GpuDrivenResources::getMainMaxDrawCount(uint32_t frameIndex) const
{
	if (frameIndex >= kMaxFramesInFlight) return 0;
	const FrameData& frame = frames_[frameIndex];
	if (!frame.mainIndirectCmdBuffer.buffer) return 0;
	return static_cast<uint32_t>(frame.mainIndirectCmdBuffer.size / sizeof(VkDrawIndirectCommand));
}

uint32_t GpuDrivenResources::getShadowInstanceOffset(uint32_t frameIndex, GpuDrivenDrawQueue queue) const
{
	if (frameIndex >= kMaxFramesInFlight) return 0;
	const FrameData& frame = frames_[frameIndex];
	switch (queue) {
	case GpuDrivenDrawQueue::Opaque:
		return frame.shadowOpaqueInstanceOffset;
	case GpuDrivenDrawQueue::Cutout:
		return frame.shadowCutoutInstanceOffset;
	default:
		return 0;
	}
}

uint32_t GpuDrivenResources::getShadowInstanceCount(uint32_t frameIndex, GpuDrivenDrawQueue queue) const
{
	if (frameIndex >= kMaxFramesInFlight) return 0;
	const FrameData& frame = frames_[frameIndex];
	switch (queue) {
	case GpuDrivenDrawQueue::Opaque:
		return frame.shadowOpaqueInstanceCount;
	case GpuDrivenDrawQueue::Cutout:
		return frame.shadowCutoutInstanceCount;
	default:
		return 0;
	}
}

uint32_t GpuDrivenResources::getShadowMaxDrawCount(uint32_t frameIndex, GpuDrivenDrawQueue queue) const
{
	if (frameIndex >= kMaxFramesInFlight) return 0;
	const FrameData& frame = frames_[frameIndex];
	VkBuffer buffer = VK_NULL_HANDLE;
	switch (queue) {
	case GpuDrivenDrawQueue::Opaque:
		buffer = frame.shadowOpaqueIndirectCmdBuffer.buffer;
		break;
	case GpuDrivenDrawQueue::Cutout:
		buffer = frame.shadowCutoutIndirectCmdBuffer.buffer;
		break;
	default:
		break;
	}
	if (!buffer) return 0;
	switch (queue) {
	case GpuDrivenDrawQueue::Opaque:
		return static_cast<uint32_t>(frame.shadowOpaqueIndirectCmdBuffer.size / sizeof(VkDrawIndirectCommand));
	case GpuDrivenDrawQueue::Cutout:
		return static_cast<uint32_t>(frame.shadowCutoutIndirectCmdBuffer.size / sizeof(VkDrawIndirectCommand));
	default:
		return 0;
	}
}

VkBuffer GpuDrivenResources::getMainIndirectCmdBuffer(uint32_t frameIndex) const
{
	if (frameIndex >= kMaxFramesInFlight) return VK_NULL_HANDLE;
	return frames_[frameIndex].mainIndirectCmdBuffer.buffer;
}

VkBuffer GpuDrivenResources::getMainDrawCountBuffer(uint32_t frameIndex) const
{
	if (frameIndex >= kMaxFramesInFlight) return VK_NULL_HANDLE;
	return frames_[frameIndex].mainDrawCountBuffer.buffer;
}

VkBuffer GpuDrivenResources::getShadowIndirectCmdBuffer(uint32_t frameIndex, GpuDrivenDrawQueue queue) const
{
	if (frameIndex >= kMaxFramesInFlight) return VK_NULL_HANDLE;
	switch (queue) {
	case GpuDrivenDrawQueue::Opaque:
		return frames_[frameIndex].shadowOpaqueIndirectCmdBuffer.buffer;
	case GpuDrivenDrawQueue::Cutout:
		return frames_[frameIndex].shadowCutoutIndirectCmdBuffer.buffer;
	default:
		return VK_NULL_HANDLE;
	}
}

VkBuffer GpuDrivenResources::getShadowDrawCountBuffer(uint32_t frameIndex, GpuDrivenDrawQueue queue) const
{
	if (frameIndex >= kMaxFramesInFlight) return VK_NULL_HANDLE;
	switch (queue) {
	case GpuDrivenDrawQueue::Opaque:
		return frames_[frameIndex].shadowOpaqueDrawCountBuffer.buffer;
	case GpuDrivenDrawQueue::Cutout:
		return frames_[frameIndex].shadowCutoutDrawCountBuffer.buffer;
	default:
		return VK_NULL_HANDLE;
	}
}

VkDeviceSize GpuDrivenResources::getIndirectCmdStride() const
{
	return sizeof(VkDrawIndirectCommand);
}

VkDescriptorSet GpuDrivenResources::getGraphicsDescriptorSet(uint32_t frameIndex) const
{
	if (frameIndex >= kMaxFramesInFlight) return VK_NULL_HANDLE;
	return frames_[frameIndex].graphicsDescriptorSet;
}

VkDescriptorSet GpuDrivenResources::getMainComputeDescriptorSet(uint32_t frameIndex) const
{
	if (frameIndex >= kMaxFramesInFlight) return VK_NULL_HANDLE;
	return frames_[frameIndex].computeDescriptorSetMain;
}

VkDescriptorSet GpuDrivenResources::getShadowComputeDescriptorSet(uint32_t frameIndex, GpuDrivenDrawQueue queue) const
{
	if (frameIndex >= kMaxFramesInFlight) return VK_NULL_HANDLE;
	switch (queue) {
	case GpuDrivenDrawQueue::Opaque:
		return frames_[frameIndex].computeDescriptorSetShadowOpaque;
	case GpuDrivenDrawQueue::Cutout:
		return frames_[frameIndex].computeDescriptorSetShadowCutout;
	default:
		return VK_NULL_HANDLE;
	}
}

VkPipelineLayout GpuDrivenResources::getGraphicsPipelineLayout() const
{
	return graphicsPipelineLayout_;
}

VkPipeline GpuDrivenResources::getGraphicsPipeline(VkRenderPass renderPass, GpuDrivenDrawQueue queue, bool wireframe, bool linearToneMap) const
{
	if (renderPass == VK_NULL_HANDLE) return VK_NULL_HANDLE;
	auto it = graphicsPipelinesByRenderPass_.find(uint64_t(renderPass));
	if (it == graphicsPipelinesByRenderPass_.end()) return VK_NULL_HANDLE;
	const GraphicsPipelineSet& pipelines = it->second;

	if (queue == GpuDrivenDrawQueue::Cutout) {
		if (linearToneMap && pipelines.cutoutLinear) return pipelines.cutoutLinear;
		if (pipelines.cutout) return pipelines.cutout;
	}

	if (queue == GpuDrivenDrawQueue::Transparent || queue == GpuDrivenDrawQueue::Transmission) {
		if (linearToneMap && pipelines.transparentLinear) return pipelines.transparentLinear;
		if (pipelines.transparent) return pipelines.transparent;
	}

	if (linearToneMap) {
		if (wireframe && pipelines.wireframeLinear) return pipelines.wireframeLinear;
		if (pipelines.solidLinear) return pipelines.solidLinear;
	}
	if (wireframe && pipelines.wireframe) return pipelines.wireframe;
	return pipelines.solid;
}

VkPipeline GpuDrivenResources::getGraphicsPipeline(VkRenderPass renderPass, bool wireframe, bool linearToneMap) const
{
	return getGraphicsPipeline(renderPass, GpuDrivenDrawQueue::Opaque, wireframe, linearToneMap);
}

VkPipeline GpuDrivenResources::getGraphicsPipeline(bool wireframe, bool linearToneMap) const
{
	return getGraphicsPipeline(defaultGraphicsRenderPass_, GpuDrivenDrawQueue::Opaque, wireframe, linearToneMap);
}

VkPipeline GpuDrivenResources::getShadowGraphicsPipeline(GpuDrivenDrawQueue queue) const
{
	if (queue == GpuDrivenDrawQueue::Cutout && shadowCutoutGraphicsPipeline_ != VK_NULL_HANDLE) return shadowCutoutGraphicsPipeline_;
	if (queue == GpuDrivenDrawQueue::Opaque) return shadowGraphicsPipeline_;
	return VK_NULL_HANDLE;
}

VkPipelineLayout GpuDrivenResources::getComputePipelineLayout() const
{
	return computePipelineLayout_;
}

VkPipeline GpuDrivenResources::getComputePipeline() const
{
	return computePipeline_;
}

const std::vector<PrimitiveGpu>& GpuDrivenResources::primitiveArrayCpu() const
{
	return primitiveArrayCpu_;
}

void GpuDrivenResources::applyDebugLabels(const GLTFDebugLabelHelper* debugLabel) const
{
	if (!debugLabel) return;
	debugLabel->setDescriptorSetLayout(graphicsDescriptorSetLayout_, "GDR.DescriptorSetLayout.Graphics");
	debugLabel->setDescriptorSetLayout(computeDescriptorSetLayout_, "GDR.DescriptorSetLayout.Compute");
	debugLabel->setPipelineLayout(graphicsPipelineLayout_, "GDR.PipelineLayout.Graphics");
	debugLabel->setPipelineLayout(computePipelineLayout_, "GDR.PipelineLayout.Compute");
	for (const auto& entry : graphicsPipelinesByRenderPass_) {
		const uint64_t renderPassKey = entry.first;
		const GraphicsPipelineSet& pipelines = entry.second;
		const std::string suffix = ".RP." + std::to_string(renderPassKey);
		debugLabel->setPipeline(pipelines.solid, "GDR.Pipeline.Graphics.Solid" + suffix);
		debugLabel->setPipeline(pipelines.wireframe, "GDR.Pipeline.Graphics.Wireframe" + suffix);
		debugLabel->setPipeline(pipelines.solidLinear, "GDR.Pipeline.Graphics.Linear.Solid" + suffix);
		debugLabel->setPipeline(pipelines.wireframeLinear, "GDR.Pipeline.Graphics.Linear.Wireframe" + suffix);
		debugLabel->setPipeline(pipelines.cutout, "GDR.Pipeline.Graphics.Cutout" + suffix);
		debugLabel->setPipeline(pipelines.cutoutLinear, "GDR.Pipeline.Graphics.Linear.Cutout" + suffix);
		debugLabel->setPipeline(pipelines.transparent, "GDR.Pipeline.Graphics.Transparent" + suffix);
		debugLabel->setPipeline(pipelines.transparentLinear, "GDR.Pipeline.Graphics.Linear.Transparent" + suffix);
	}
	debugLabel->setPipeline(shadowGraphicsPipeline_, "GDR.Pipeline.Graphics.Shadow");
	debugLabel->setPipeline(shadowCutoutGraphicsPipeline_, "GDR.Pipeline.Graphics.Shadow.Cutout");
	debugLabel->setPipeline(computePipeline_, "GDR.Pipeline.Compute.Cull");

	debugLabel->setBuffer(materialArrayBuffer_.buffer, "GDR.Buffer.MaterialArray");
	debugLabel->setBuffer(primitiveArrayBuffer_.buffer, "GDR.Buffer.PrimitiveArray");
	for (uint32_t frameIndex = 0; frameIndex < kMaxFramesInFlight; ++frameIndex) {
		const FrameData& frame = frames_[frameIndex];
		debugLabel->setBuffer(frame.instanceArrayBuffer.buffer, "GDR.Buffer.InstanceArray." + std::to_string(frameIndex));
		debugLabel->setBuffer(frame.mainIndirectCmdBuffer.buffer, "GDR.Buffer.MainIndirectCmd." + std::to_string(frameIndex));
		debugLabel->setBuffer(frame.mainDrawCountBuffer.buffer, "GDR.Buffer.MainDrawCount." + std::to_string(frameIndex));
		debugLabel->setBuffer(frame.shadowOpaqueIndirectCmdBuffer.buffer, "GDR.Buffer.ShadowOpaqueIndirectCmd." + std::to_string(frameIndex));
		debugLabel->setBuffer(frame.shadowOpaqueDrawCountBuffer.buffer, "GDR.Buffer.ShadowOpaqueDrawCount." + std::to_string(frameIndex));
		debugLabel->setBuffer(frame.shadowCutoutIndirectCmdBuffer.buffer, "GDR.Buffer.ShadowCutoutIndirectCmd." + std::to_string(frameIndex));
		debugLabel->setBuffer(frame.shadowCutoutDrawCountBuffer.buffer, "GDR.Buffer.ShadowCutoutDrawCount." + std::to_string(frameIndex));
	}
}
