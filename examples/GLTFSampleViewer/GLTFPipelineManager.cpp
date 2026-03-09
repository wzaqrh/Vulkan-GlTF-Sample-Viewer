#include "GLTFPipelineManager.h"

bool GLTFPipelineManager::configure(const GLTFPipelineConfig& config)
{
	const bool deviceChanged = (config_.device != config.device);
	if (deviceChanged) {
		destroy();
	}
	else {
		const bool pipelineStateChanged = (config_.sampleCount != config.sampleCount) || (config_.pipelineCache != config.pipelineCache);
		if (pipelineStateChanged) {
			clearPipelineCaches();
		}
	}

	config_ = config;
	if (!config_.device || !config_.renderPass || !config_.loadShader) return false;

	if (!modelPipelineLayout_ && !createPipelineLayout(modelPipelineLayout_)) return false;
	if (!skyboxPipelineLayout_ && !createPipelineLayout(skyboxPipelineLayout_)) return false;
	return true;
}

static PipelineVariantKey buildPipelineKey(const ConstantValue& constants, VkRenderPass renderPass, const std::string& vertShader, const std::string& fragShader, const ShaderMacros& macros)
{
	PipelineVariantKey key;
	key.constants = constants;
	key.renderPass = uint64_t(renderPass);
	key.vertexVariant.shaderName = vertShader;
	key.vertexVariant.macros = macros;
	key.fragmentVariant.shaderName = fragShader;
	key.fragmentVariant.macros = macros;
	return key;
}

bool GLTFPipelineManager::ensureModelPipeline(const ConstantValue& constants, const ShaderMacros& macros)
{
	const PipelineVariantKey key = buildPipelineKey(constants, config_.renderPass, config_.modelVertexShader, config_.modelFragmentShader, macros);
	if (modelPipelines_.count(key)) {
		++cacheStats_.modelHit;
		cacheStats_.modelLive = static_cast<uint32_t>(modelPipelines_.size());
		return true;
	}
	++cacheStats_.modelMiss;

	GLTFPipelineSet pipeline;
	pipeline.layout = modelPipelineLayout_;
	if (!createPipeline(config_.modelVertexShader, config_.modelFragmentShader, constants, macros, pipeline)) {
		destroyPipelineSet(pipeline);
		return false;
	}
	modelPipelines_[key] = pipeline;
	++cacheStats_.modelCreate;
	cacheStats_.modelLive = static_cast<uint32_t>(modelPipelines_.size());
	return true;
}

bool GLTFPipelineManager::ensureSkyboxPipeline(const ConstantValue& constants, const ShaderMacros& macros)
{
	const PipelineVariantKey key = buildPipelineKey(constants, config_.renderPass, config_.skyVertexShader, config_.skyFragmentShader, macros);
	if (skyboxPipelines_.count(key)) {
		++cacheStats_.skyboxHit;
		cacheStats_.skyboxLive = static_cast<uint32_t>(skyboxPipelines_.size());
		return true;
	}
	++cacheStats_.skyboxMiss;

	GLTFPipelineSet pipeline;
	pipeline.layout = skyboxPipelineLayout_;
	if (!createPipeline(config_.skyVertexShader, config_.skyFragmentShader, constants, macros, pipeline)) {
		destroyPipelineSet(pipeline);
		return false;
	}
	skyboxPipelines_[key] = pipeline;
	++cacheStats_.skyboxCreate;
	cacheStats_.skyboxLive = static_cast<uint32_t>(skyboxPipelines_.size());
	return true;
}

const GLTFPipelineSet* GLTFPipelineManager::findModelPipeline(const ConstantValue& constants, const ShaderMacros& macros) const
{
	const PipelineVariantKey key = buildPipelineKey(constants, config_.renderPass, config_.modelVertexShader, config_.modelFragmentShader, macros);
	auto it = modelPipelines_.find(key);
	return (it != modelPipelines_.end()) ? &it->second : nullptr;
}

const GLTFPipelineSet* GLTFPipelineManager::findSkyboxPipeline(const ConstantValue& constants, const ShaderMacros& macros) const
{
	const PipelineVariantKey key = buildPipelineKey(constants, config_.renderPass, config_.skyVertexShader, config_.skyFragmentShader, macros);
	auto it = skyboxPipelines_.find(key);
	return (it != skyboxPipelines_.end()) ? &it->second : nullptr;
}

void GLTFPipelineManager::destroy()
{
	clearPipelineCaches();

	vkSafeDestroyPipelineLayout(config_.device, modelPipelineLayout_);
	vkSafeDestroyPipelineLayout(config_.device, skyboxPipelineLayout_);
	modelPipelineLayout_ = VK_NULL_HANDLE;
	skyboxPipelineLayout_ = VK_NULL_HANDLE;
	config_ = {};
	cacheStats_ = {};
}

void GLTFPipelineManager::purgePipelinesForRenderPass(VkRenderPass renderPass)
{
	if (!config_.device || renderPass == VK_NULL_HANDLE) return;

	const uint64_t renderPassKey = uint64_t(renderPass);
	for (auto it = modelPipelines_.begin(); it != modelPipelines_.end(); ) {
		if (it->first.renderPass != renderPassKey) {
			++it;
			continue;
		}
		destroyPipelineSet(it->second);
		it = modelPipelines_.erase(it);
	}
	cacheStats_.modelLive = static_cast<uint32_t>(modelPipelines_.size());

	for (auto it = skyboxPipelines_.begin(); it != skyboxPipelines_.end(); ) {
		if (it->first.renderPass != renderPassKey) {
			++it;
			continue;
		}
		destroyPipelineSet(it->second);
		it = skyboxPipelines_.erase(it);
	}
	cacheStats_.skyboxLive = static_cast<uint32_t>(skyboxPipelines_.size());
}

bool GLTFPipelineManager::createPipelineLayout(VkPipelineLayout& layout)
{
	VkPipelineLayoutCreateInfo pipelineLayoutCI = vks::initializers::pipelineLayoutCreateInfo(config_.descriptorSetLayouts.data(), config_.descriptorSetLayouts.size());
	std::vector<VkPushConstantRange> pushConstantRanges = {
		vks::initializers::pushConstantRange(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(PushConsts), 0),
	};
	pipelineLayoutCI.pushConstantRangeCount = static_cast<uint32_t>(pushConstantRanges.size());
	pipelineLayoutCI.pPushConstantRanges = pushConstantRanges.data();
	VK_CHECK_RESULT(vkCreatePipelineLayout(config_.device, &pipelineLayoutCI, nullptr, &layout));
	return true;
}

bool GLTFPipelineManager::createPipeline(const std::string& vertShader, const std::string& fragShader, const ConstantValue& constants, const ShaderMacros& macros, GLTFPipelineSet& outPipeline)
{
	VkPipelineVertexInputStateCreateInfo vertexInputStateCI = vks::initializers::pipelineVertexInputStateCreateInfo();
	const std::vector<VkVertexInputBindingDescription> vertexInputBindings = {
		vks::initializers::vertexInputBindingDescription(0, config_.vertexStride, VK_VERTEX_INPUT_RATE_VERTEX),
	};
	vertexInputStateCI.vertexBindingDescriptionCount = static_cast<uint32_t>(vertexInputBindings.size());
	vertexInputStateCI.pVertexBindingDescriptions = vertexInputBindings.data();
	vertexInputStateCI.vertexAttributeDescriptionCount = static_cast<uint32_t>(config_.vertexAttributes.size());
	vertexInputStateCI.pVertexAttributeDescriptions = config_.vertexAttributes.data();

	VkPipelineInputAssemblyStateCreateInfo inputAssemblyStateCI = vks::initializers::pipelineInputAssemblyStateCreateInfo(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, 0, VK_FALSE);
	VkPipelineRasterizationStateCreateInfo rasterizationStateCI = vks::initializers::pipelineRasterizationStateCreateInfo(VK_POLYGON_MODE_FILL, VK_CULL_MODE_BACK_BIT, VK_FRONT_FACE_COUNTER_CLOCKWISE, 0);
	VkPipelineColorBlendAttachmentState blendAttachmentStateCI = vks::initializers::pipelineColorBlendAttachmentState(0xf, VK_FALSE);
	VkPipelineColorBlendStateCreateInfo colorBlendStateCI = vks::initializers::pipelineColorBlendStateCreateInfo(1, &blendAttachmentStateCI);
	VkPipelineDepthStencilStateCreateInfo depthStencilStateCI = vks::initializers::pipelineDepthStencilStateCreateInfo(VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS_OR_EQUAL);
	VkPipelineViewportStateCreateInfo viewportStateCI = vks::initializers::pipelineViewportStateCreateInfo(1, 1, 0);
	VkPipelineMultisampleStateCreateInfo multisampleStateCI = vks::initializers::pipelineMultisampleStateCreateInfo(config_.sampleCount, 0);
	const std::vector<VkDynamicState> dynamicStateEnables = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
	VkPipelineDynamicStateCreateInfo dynamicStateCI = vks::initializers::pipelineDynamicStateCreateInfo(dynamicStateEnables.data(), static_cast<uint32_t>(dynamicStateEnables.size()), 0);

	std::array<VkPipelineShaderStageCreateInfo, 2> shaderStages = {
		config_.loadShader(vertShader, macros),
		config_.loadShader(fragShader, macros)
	};

	std::vector<VkSpecializationMapEntry> constantEntries;
	constantEntries.reserve(ConstantValue::kCount);
	for (size_t constantId = 0; constantId < ConstantValue::kCount; ++constantId) {
		constantEntries.push_back(vks::initializers::specializationMapEntry(static_cast<uint32_t>(constantId), static_cast<uint32_t>(sizeof(int) * constantId), sizeof(int)));
	}
	VkSpecializationInfo specInfo = vks::initializers::specializationInfo(constantEntries, constants.byteSize(), constants.data());
	shaderStages[0].pSpecializationInfo = &specInfo;
	shaderStages[1].pSpecializationInfo = &specInfo;

	VkGraphicsPipelineCreateInfo pipelineCI = vks::initializers::pipelineCreateInfo(outPipeline.layout, config_.renderPass, 0);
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

	auto createSinglePipeline = [&](VkPipeline& outPipelineHandle) -> bool {
		VkResult result = vkCreateGraphicsPipelines(config_.device, config_.pipelineCache, 1, &pipelineCI, nullptr, &outPipelineHandle);
		return result == VK_SUCCESS;
	};

	rasterizationStateCI.polygonMode = VK_POLYGON_MODE_FILL;
	if (!createSinglePipeline(outPipeline.solid)) return false;

	if (config_.fillModeNonSolid) {
		rasterizationStateCI.polygonMode = VK_POLYGON_MODE_LINE;
		if (!createSinglePipeline(outPipeline.wireframe)) return false;
		rasterizationStateCI.polygonMode = VK_POLYGON_MODE_FILL;
	}

	blendAttachmentStateCI.blendEnable = VK_FALSE;
	depthStencilStateCI.depthWriteEnable = VK_TRUE;
	if (!createSinglePipeline(outPipeline.cutout)) return false;
	if (!createSinglePipeline(outPipeline.transmission)) return false;

	blendAttachmentStateCI.blendEnable = VK_TRUE;
	blendAttachmentStateCI.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
	blendAttachmentStateCI.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	blendAttachmentStateCI.colorBlendOp = VK_BLEND_OP_ADD;
	blendAttachmentStateCI.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
	blendAttachmentStateCI.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	blendAttachmentStateCI.alphaBlendOp = VK_BLEND_OP_ADD;
	depthStencilStateCI.depthWriteEnable = VK_FALSE;
	if (!createSinglePipeline(outPipeline.transparent)) return false;
	return true;
}

void GLTFPipelineManager::destroyPipelineSet(GLTFPipelineSet& pipelineSet) const
{
	vkSafeDestroyPipeline(config_.device, pipelineSet.solid);
	vkSafeDestroyPipeline(config_.device, pipelineSet.wireframe);
	vkSafeDestroyPipeline(config_.device, pipelineSet.cutout);
	vkSafeDestroyPipeline(config_.device, pipelineSet.transmission);
	vkSafeDestroyPipeline(config_.device, pipelineSet.transparent);
	pipelineSet.solid = VK_NULL_HANDLE;
	pipelineSet.wireframe = VK_NULL_HANDLE;
	pipelineSet.cutout = VK_NULL_HANDLE;
	pipelineSet.transmission = VK_NULL_HANDLE;
	pipelineSet.transparent = VK_NULL_HANDLE;
}

void GLTFPipelineManager::clearPipelineCaches()
{
	for (auto& it : modelPipelines_) destroyPipelineSet(it.second);
	modelPipelines_.clear();
	cacheStats_.modelLive = 0;

	for (auto& it : skyboxPipelines_) destroyPipelineSet(it.second);
	skyboxPipelines_.clear();
	cacheStats_.skyboxLive = 0;
}
