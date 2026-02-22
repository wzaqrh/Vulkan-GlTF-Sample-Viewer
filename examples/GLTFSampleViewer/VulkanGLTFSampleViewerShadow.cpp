#include "VulkanGLTFSampleViewer.h"
#include <cmath>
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
}

void ShadowPassResources::destroy(VkDevice device, VkDescriptorPool descriptorPoolIn)
{
	vkSafeFreeDescriptorSets(device, descriptorPoolIn, 1, cameraDescriptorSet);
	cameraUniformBuffer.destroy();
	if (framebuffer) framebuffer->destroy();
	vkSafeDestroyPipeline(device, pipeline);
	vkSafeDestroyPipelineLayout(device, pipelineLayout);
	pipeline = VK_NULL_HANDLE;
	pipelineLayout = VK_NULL_HANDLE;
	cameraDescriptorSet = VK_NULL_HANDLE;
	descriptorPool = VK_NULL_HANDLE;
	zHysteresisValid = false;
	zNearDepth = 0.0f;
	zFarDepth = 0.0f;
	framebuffer.reset();
	cameraParams = {};
}

bool VulkanGLTFSampleViewer::createShadowPassResources()
{
	shadowPass_.destroy(device, descriptorPool);
	shadowPass_.descriptorPool = descriptorPool;
	if (!model_ || !cameraFac_ || !mtlFac_ || !enviroment_ || !lightMgr_) return false;

	shadowPass_.framebuffer = std::make_shared<vks::Framebuffer>(vulkanDevice);
	shadowPass_.framebuffer->width = shadowPass_.mapSize;
	shadowPass_.framebuffer->height = shadowPass_.mapSize;
	shadowPass_.framebuffer->addAttachment(vks::makeAttachmentCreateInfo(
		shadowPass_.mapSize, shadowPass_.mapSize,
		depthFormat,
		VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		VK_SAMPLE_COUNT_1_BIT,
		VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
		VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL
	));
	std::vector<VkSubpassDependency> dependencies(2);
	{
		auto& dep0 = dependencies[0];
		dep0.srcSubpass = VK_SUBPASS_EXTERNAL;
		dep0.dstSubpass = 0;
		dep0.srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dep0.dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dep0.srcAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		dep0.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		dep0.dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

		auto& dep1 = dependencies[1];
		dep1.srcSubpass = 0;
		dep1.dstSubpass = VK_SUBPASS_EXTERNAL;
		dep1.srcStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dep1.dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
		dep1.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		dep1.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
		dep1.dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;
	}
	VK_CHECK_RESULT(shadowPass_.framebuffer->createRenderPass(dependencies));
	VK_CHECK_RESULT(shadowPass_.framebuffer->createSampler(VK_FILTER_LINEAR, VK_FILTER_LINEAR, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER));
	lightMgr_->setShadowMap(
		shadowPass_.framebuffer->attachments[0].view,
		shadowPass_.framebuffer->sampler,
		VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
	{
		std::vector<VkWriteDescriptorSet> writeDescriptorSet;
		lightMgr_->uploadDescriptorSet2Gpu(writeDescriptorSet);
		vkUpdateDescriptorSets(device, static_cast<uint32_t>(writeDescriptorSet.size()), writeDescriptorSet.data(), 0, nullptr);
	}

	VkDescriptorSetAllocateInfo allocInfo = vks::initializers::descriptorSetAllocateInfo(descriptorPool, &cameraFac_->descriptorSetLayout, 1);
	VK_CHECK_RESULT(vkAllocateDescriptorSets(device, &allocInfo, &shadowPass_.cameraDescriptorSet));
	VK_CHECK_RESULT(vulkanDevice->createBuffer(
		VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
		&shadowPass_.cameraUniformBuffer,
		sizeof(CameraUniforms)));
	std::vector<VkWriteDescriptorSet> writeDescriptorSet;
	writeDescriptorSet.push_back(vks::initializers::writeDescriptorSet(
		shadowPass_.cameraDescriptorSet,
		VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
		CAMERA_BINDING,
		&shadowPass_.cameraUniformBuffer.descriptor));
	vkUpdateDescriptorSets(device, static_cast<uint32_t>(writeDescriptorSet.size()), writeDescriptorSet.data(), 0, nullptr);

	std::array<VkDescriptorSetLayout, SET_COUNT> descriptorSetLayouts = {
		enviroment_->descriptorSetLayout,
		cameraFac_->descriptorSetLayout,
		lightMgr_->descriptorSetLayout,
		mtlFac_->getDescriptorSetLayout(),
		model_->skeletonDSLayout
	};
	VkPipelineLayoutCreateInfo pipelineLayoutCI = vks::initializers::pipelineLayoutCreateInfo(descriptorSetLayouts.data(), descriptorSetLayouts.size());
	std::vector<VkPushConstantRange> pushConstantRanges = {
		vks::initializers::pushConstantRange(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(PushConsts), 0),
	};
	pipelineLayoutCI.pushConstantRangeCount = static_cast<uint32_t>(pushConstantRanges.size());
	pipelineLayoutCI.pPushConstantRanges = pushConstantRanges.data();
	VK_CHECK_RESULT(vkCreatePipelineLayout(device, &pipelineLayoutCI, nullptr, &shadowPass_.pipelineLayout));

	VkPipelineVertexInputStateCreateInfo vertexInputStateCI = vks::initializers::pipelineVertexInputStateCreateInfo();
	const std::vector<VkVertexInputBindingDescription> vertexInputBindings = {
		vks::initializers::vertexInputBindingDescription(0, sizeof(AnimatedModel::Vertex), VK_VERTEX_INPUT_RATE_VERTEX),
	};
	auto vertexAttributes = model_->getVertexAttributesDesc();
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

	VkPipelineShaderStageCreateInfo shaderStage = shaderMgr_->loadShaderStage("shadow_caster.vert", modelShaderMacros_);
	std::vector<VkSpecializationMapEntry> constantEntries;
	constantEntries.reserve(ConstantValue::kCount);
	for (size_t constantId = 0; constantId < ConstantValue::kCount; ++constantId) {
		constantEntries.push_back(vks::initializers::specializationMapEntry(
			static_cast<uint32_t>(constantId),
			static_cast<uint32_t>(sizeof(int) * constantId),
			sizeof(int)));
	}
	VkSpecializationInfo specInfo = vks::initializers::specializationInfo(constantEntries, constantValue_.byteSize(), constantValue_.data());
	shaderStage.pSpecializationInfo = &specInfo;

	VkGraphicsPipelineCreateInfo pipelineCI = vks::initializers::pipelineCreateInfo(shadowPass_.pipelineLayout, shadowPass_.framebuffer->renderPass, 0);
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
	VK_CHECK_RESULT(vkCreateGraphicsPipelines(device, pipelineCache, 1, &pipelineCI, nullptr, &shadowPass_.pipeline));
	if (debugLabel_) {
		debugLabel_->setRenderPass(shadowPass_.framebuffer->renderPass, "ShadowPass.RenderPass");
		debugLabel_->setFramebuffer(shadowPass_.framebuffer->framebuffer, "ShadowPass.Framebuffer");
		debugLabel_->setImage(shadowPass_.framebuffer->attachments[0].image, "ShadowPass.Depth.Image");
		debugLabel_->setImageView(shadowPass_.framebuffer->attachments[0].view, "ShadowPass.Depth.View");
		debugLabel_->setBuffer(shadowPass_.cameraUniformBuffer.buffer, "ShadowPass.Camera.UBO");
		debugLabel_->setPipelineLayout(shadowPass_.pipelineLayout, "ShadowPass.PipelineLayout");
		debugLabel_->setPipeline(shadowPass_.pipeline, "ShadowPass.Pipeline");
	}

	updateShadowCamera();
	return true;
}

void VulkanGLTFSampleViewer::updateShadowCamera()
{
	if (!model_ || !lightMgr_ || !shadowPass_.cameraUniformBuffer.buffer || !userCamera_) return;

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

	std::vector<glm::vec3> receiverPoints;
	receiverPoints.reserve(visibleObjectBoxes.size() * 8);
	for (const auto& box : visibleObjectBoxes) {
		const auto corners = getBBoxCorners(box);
		receiverPoints.insert(receiverPoints.end(), corners.begin(), corners.end());
	}

	BoundingBox receiverBBox;
	for (const auto& p : receiverPoints) receiverBBox.merge(p);
	const glm::vec3 receiverCenter = receiverBBox.center();
	float receiverRadius = 0.0f;
	for (const auto& p : receiverPoints) {
		receiverRadius = std::max(receiverRadius, glm::length(p - receiverCenter));
	}
	receiverRadius = std::max(receiverRadius, 1.0f);

	glm::vec3 eye = receiverCenter - lightDir * (receiverRadius * 2.0f + 1.0f);
	const glm::vec3 up = (std::abs(glm::dot(lightDir, glm::vec3(0.0f, 1.0f, 0.0f))) > 0.99f)
		? glm::vec3(1.0f, 0.0f, 0.0f)
		: glm::vec3(0.0f, 1.0f, 0.0f);
	glm::mat4 lightView = glm::lookAt(eye, receiverCenter, up);

	glm::vec3 lsMin(std::numeric_limits<float>::max());
	glm::vec3 lsMax(-std::numeric_limits<float>::max());
	for (const auto& point : receiverPoints) {
		glm::vec3 p = glm::vec3(lightView * glm::vec4(point, 1.0f));
		lsMin = glm::min(lsMin, p);
		lsMax = glm::max(lsMax, p);
	}

	const float candidateNearDepth = std::max(0.0f, -lsMax.z);
	const float candidateReceiverFarDepth = std::max(candidateNearDepth + 0.001f, -lsMin.z);
	const float casterExtrusion = std::max(2.0f, candidateReceiverFarDepth - candidateNearDepth);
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
			shadowPass_.zHysteresisValid,
			shadowPass_.zNearDepth, shadowPass_.zFarDepth,
			stabilizedNearDepth, stabilizedFarDepth);
	} else {
		shadowPass_.zHysteresisValid = false;
		shadowPass_.zNearDepth = candidateNearDepth;
		shadowPass_.zFarDepth = candidateFarDepth;
	}

	eye += lightDir * stabilizedNearDepth;
	const glm::vec3 lookAtTarget = receiverCenter + lightDir * stabilizedNearDepth;
	lightView = glm::lookAt(eye, lookAtTarget, up);

	lsMin = glm::vec3(std::numeric_limits<float>::max());
	lsMax = glm::vec3(-std::numeric_limits<float>::max());
	for (const auto& point : receiverPoints) {
		glm::vec3 p = glm::vec3(lightView * glm::vec4(point, 1.0f));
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

	shadowPass_.cameraParams.u_ViewMatrix = lightView;
	shadowPass_.cameraParams.u_ProjectionMatrix = lightProj;
	shadowPass_.cameraParams.u_Camera = eye;
	shadowPass_.cameraParams.u_Exposure = 1.0f;
	lightMgr_->params.u_ShadowViewProjection = lightProj * lightView;
	lightMgr_->params.u_ShadowEnabled = 1;
	lightMgr_->uploadParams2Gpu();

	VK_CHECK_RESULT(shadowPass_.cameraUniformBuffer.map());
	memcpy(shadowPass_.cameraUniformBuffer.mapped, &shadowPass_.cameraParams, sizeof(shadowPass_.cameraParams));
	shadowPass_.cameraUniformBuffer.unmap();
}

void VulkanGLTFSampleViewer::recordShadowCasterPass(VkCommandBuffer cmd, std::vector<SceneDrawBatch>& sceneBatches)
{
	if (!shadowPass_.pipeline || !shadowPass_.pipelineLayout || !shadowPass_.framebuffer) return;

	updateShadowCamera();

	VkClearValue clearValue{};
	clearValue.depthStencil = { 1.0f, 0 };

	VkRenderPassBeginInfo renderPassBeginInfo = vks::initializers::renderPassBeginInfo();
	renderPassBeginInfo.renderPass = shadowPass_.framebuffer->renderPass;
	renderPassBeginInfo.renderArea.offset = { 0, 0 };
	renderPassBeginInfo.renderArea.extent = { shadowPass_.mapSize, shadowPass_.mapSize };
	renderPassBeginInfo.clearValueCount = 1;
	renderPassBeginInfo.pClearValues = &clearValue;
	renderPassBeginInfo.framebuffer = shadowPass_.framebuffer->framebuffer;

	vkCmdBeginRenderPass(cmd, &renderPassBeginInfo, VK_SUBPASS_CONTENTS_INLINE);
	{
		const VkViewport viewport = vks::initializers::viewport(
			static_cast<float>(shadowPass_.mapSize),
			static_cast<float>(shadowPass_.mapSize),
			0.0f, 1.0f);
		vkCmdSetViewport(cmd, 0, 1, &viewport);

		const VkRect2D scissor = vks::initializers::rect2D(shadowPass_.mapSize, shadowPass_.mapSize, 0, 0);
		vkCmdSetScissor(cmd, 0, 1, &scissor);

		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, shadowPass_.pipeline);
		vkCmdBindDescriptorSets(
			cmd, VK_PIPELINE_BIND_POINT_GRAPHICS,
			shadowPass_.pipelineLayout,
			CAMERA_SET, 1, &shadowPass_.cameraDescriptorSet,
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
}
