#include "VulkanGLTFSampleViewer.h"
#include "StringHelper.h"
#include "TimeProfile.h"
#include "RenderGraph/FrameGraph.hpp"
#include "RenderGraph/FrameGraphFunctions.hpp"
#include "RenderGraph/GraphContext.hpp"
#include "RenderGraph/ResourceHandler.hpp"
#include "RenderGraph/RunnableGraph.hpp"
#include "RenderGraph/RunnablePass.hpp"
#include "RenderGraph/RunnablePasses/RenderPass.hpp"
#include <algorithm>

namespace
{
std::vector<VkClearValue> buildMainPassClearValues(bool isMSAAEnabled, VkClearColorValue clearColor)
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

glm::vec4 normalizePlane(glm::vec4 plane)
{
	const float len = glm::length(glm::vec3(plane));
	if (len > 1e-6f) plane /= len;
	return plane;
}

void extractFrustumPlanesFromMatrix(const glm::mat4& matrix, std::array<glm::vec4, 6>& outPlanes)
{
	const glm::vec4 row0(matrix[0][0], matrix[1][0], matrix[2][0], matrix[3][0]);
	const glm::vec4 row1(matrix[0][1], matrix[1][1], matrix[2][1], matrix[3][1]);
	const glm::vec4 row2(matrix[0][2], matrix[1][2], matrix[2][2], matrix[3][2]);
	const glm::vec4 row3(matrix[0][3], matrix[1][3], matrix[2][3], matrix[3][3]);

	outPlanes[0] = normalizePlane(row3 + row0);
	outPlanes[1] = normalizePlane(row3 - row0);
	outPlanes[2] = normalizePlane(row3 + row1);
	outPlanes[3] = normalizePlane(row3 - row1);
	outPlanes[4] = normalizePlane(row2);
	outPlanes[5] = normalizePlane(row3 - row2);
}

void clearDrawCountBufferForCompute(VkCommandBuffer cmd, VkBuffer drawCountBuffer)
{
	if (drawCountBuffer == VK_NULL_HANDLE) return;

	vkCmdFillBuffer(cmd, drawCountBuffer, 0, sizeof(uint32_t), 0u);

	VkBufferMemoryBarrier bufferBarrier = vks::initializers::bufferMemoryBarrier();
	bufferBarrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
	bufferBarrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
	bufferBarrier.buffer = drawCountBuffer;
	bufferBarrier.offset = 0;
	bufferBarrier.size = sizeof(uint32_t);
	vkCmdPipelineBarrier(
		cmd,
		VK_PIPELINE_STAGE_TRANSFER_BIT,
		VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
		0,
		0, nullptr,
		1, &bufferBarrier,
		0, nullptr);
}
}

void VulkanGLTFSampleViewer::buildSceneDrawBatches(std::vector<SceneDrawBatch>& sceneBatches)
{
	sceneBatches.clear();
	sceneBatches.reserve(sceneModels_.size());
	for (auto& modelHandle : sceneModels_) {
		if (!modelHandle) continue;

		SceneDrawBatch batch;
		batch.model = modelHandle.get();
		modelHandle->getDrawableQueueGroup(batch.drawables, *userCamera_, modelHandle->rootTransform_);
		sceneBatches.push_back(batch);
	}
}

#if !GLTF_USE_RENDERGRAPH
void VulkanGLTFSampleViewer::recordScenePasses(VkCommandBuffer cmd, int currentBuffer)
{
	std::vector<VkClearValue> clearValues;
	defaultClearColor = { { 0.886, 0.886, 0.886, 1.0f } };
	if (isMSAAEnabled())
	{
		clearValues.resize(3);
		clearValues[0].color = defaultClearColor;
		clearValues[1].color = defaultClearColor;
		clearValues[2].depthStencil = { 1.0f, 0 };
	}
	else
	{
		clearValues.resize(2);
		clearValues[0].color = defaultClearColor;
		clearValues[1].depthStencil = { 1.0f, 0 };
	}

	std::vector<SceneDrawBatch> sceneBatches;
	buildSceneDrawBatches(sceneBatches);
	for (auto& batch : sceneBatches) {
		batch.drawables.sortTransparentQueueByDepth();
		batch.drawables.sortTransmissionQueueByDepth();
	}
	DrawableQueueGroup skyDQG;
	skyBox_->getDrawableQueueGroup(skyDQG, *userCamera_);
	recordShadowCasterPass(cmd, sceneBatches);

	const VkViewport viewport = vks::initializers::viewport((float)width, (float)height, 0.0f, 1.0f);
	vkCmdSetViewport(cmd, 0, 1, &viewport);

	const VkRect2D scissor = vks::initializers::rect2D(width, height, 0, 0);
	vkCmdSetScissor(cmd, 0, 1, &scissor);

	// descriptor set
	std::array<VkDescriptorSet, 3> descriptorSets = {
		enviroment_->getDescriptorSet(),
		userCamera_->getDescriptorSet(),
		lightMgr_->getDescriptorSet()
	};
		
	auto func_bindVboIbo = [&](AnimatedModel& mdl) -> bool {
		const Geometry* geometry = mdl.geometry_.get();
		if (!geometry) return false;
		VkDeviceSize offsets[1] = { 0 };
		vkCmdBindVertexBuffers(cmd, 0, 1, &geometry->vertexBuffer.buffer, offsets);
		vkCmdBindIndexBuffer(cmd, geometry->indexBuffer.buffer, 0, VK_INDEX_TYPE_UINT32);
		return true;
	};

	const auto* mdl_pipe = pipelineMgr_->findModelPipeline(constantValue_, modelShaderMacros_);
	const auto linearConstant = constantValue_.withToneMap(TONEMAP_LINEAR);
	const auto* mdl_linear_pipe = pipelineMgr_->findModelPipeline(linearConstant, modelShaderMacros_);
	const auto* sky_pipe = pipelineMgr_->findSkyboxPipeline(constantValue_, skyboxShaderMacros_);
	const auto* sky_linear_pipe = pipelineMgr_->findSkyboxPipeline(linearConstant, skyboxShaderMacros_);
	SAFE_ASSERT(mdl_pipe && mdl_linear_pipe && sky_pipe && sky_linear_pipe);
	const bool useSmaaPass = smaaEnabled_ && smaaPass_.isReady;

	auto func_bindPipeline = [&](const GLTFPipelineSet& mpipe) {
		// bind pipeline
		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, wireframe_ ? mpipe.wireframe : mpipe.solid);
		// bind descriptor set
		vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mpipe.layout, ENVIROMENT_SET, descriptorSets.size(), descriptorSets.data(), 0, nullptr);
	};
	auto func_beginPass = [&](VkRenderPass pass, int passWidth, int passHeight, VkFramebuffer framebuffer, const std::string& passName) {
		VkRenderPassBeginInfo renderPassBeginInfo = vks::initializers::renderPassBeginInfo();
		renderPassBeginInfo.renderPass = pass;
		renderPassBeginInfo.renderArea.offset.x = 0;
		renderPassBeginInfo.renderArea.offset.y = 0;
		renderPassBeginInfo.renderArea.extent.width = passWidth;
		renderPassBeginInfo.renderArea.extent.height = passHeight;
		renderPassBeginInfo.clearValueCount = clearValues.size();
		renderPassBeginInfo.pClearValues = clearValues.data();
		renderPassBeginInfo.framebuffer = framebuffer;
		if (debugLabel_) debugLabel_->beginCmdLabel(cmd, passName);
		vkCmdBeginRenderPass(cmd, &renderPassBeginInfo, VK_SUBPASS_CONTENTS_INLINE);
	};
	auto func_endPass = [&]() {
		vkCmdEndRenderPass(cmd);
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
	};

	auto func_draw = [&](Drawable& drawable, const GLTFPipelineSet& mpipe) {
		drawable.draw(cmd, mpipe.layout);
	};

	auto func_drawModelQueues = [&](const GLTFPipelineSet& mpipe, bool drawOpaque, bool drawTransmission, bool drawTransparent) {
		func_bindPipeline(mpipe);
		for (auto& batch : sceneBatches) {
			if (!batch.model) continue;
			if (!func_bindVboIbo(*batch.model)) continue;
			if (drawOpaque) {
				for (auto& drawable : batch.drawables.opaqueQueue_)
					func_draw(drawable, mpipe);
			}
			if (drawTransmission) {
				for (auto& drawable : batch.drawables.transmissionQueue_)
					func_draw(drawable, mpipe);
			}
			if (drawTransparent) {
				for (auto& drawable : batch.drawables.transparentQueue_)
					func_draw(drawable, mpipe);
			}
		}
	};
	if (hasTransmission_) 
	{
		func_beginPass(opaqueFramebuffer_->renderPass, opaqueFramebuffer_->width, opaqueFramebuffer_->height, opaqueFramebuffer_->framebuffer, "OpaquePass");
		{
			if (showEnviromentMap_) {
				func_bindPipeline(*sky_linear_pipe);
				if (!func_bindVboIbo(*skyBox_)) return;
				for (auto& drawable : skyDQG.opaqueQueue_)
					func_draw(drawable, *sky_linear_pipe);
			}

			func_drawModelQueues(*mdl_linear_pipe, true, false, true);
		}
		func_endPass();

		vks::tools::insertImageMemoryBarrier(
			cmd,
			opaqueFramebuffer_->attachments[isMSAAEnabled() ? 1 : 0].image,
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, 
			VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, 
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
			VkImageSubresourceRange{ VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 }
		);

		if (useSmaaPass)
		{
			func_beginPass(
				smaaPass_.sceneFramebuffer->renderPass,
				width,
				height,
				smaaPass_.sceneFramebuffer->framebuffer,
				"SMAA.ScenePass");
			{
				if (showEnviromentMap_) {
					func_bindPipeline(*sky_linear_pipe);
					if (!func_bindVboIbo(*skyBox_)) return;
					for (auto& drawable : skyDQG.opaqueQueue_)
						func_draw(drawable, *sky_linear_pipe);
				}

				func_drawModelQueues(*mdl_linear_pipe, true, true, true);
			}
			func_endPass();
			recordSmaaPasses(cmd, frameBuffers[currentBuffer], width, height, true);
		}
		else
		{
			func_beginPass(mainPass_.renderPass, width, height, frameBuffers[currentBuffer], "MainPass");
			{
				if (showEnviromentMap_) {
					func_bindPipeline(*sky_pipe);
					if (!func_bindVboIbo(*skyBox_)) return;
					for (auto& drawable : skyDQG.opaqueQueue_)
						func_draw(drawable, *sky_pipe);
				}

				func_drawModelQueues(*mdl_pipe, true, true, true);

				drawUI(cmd);
			}
			func_endPass();
		}
	}
	else
	{
		if (useSmaaPass)
		{
			func_beginPass(
				smaaPass_.sceneFramebuffer->renderPass,
				width,
				height,
				smaaPass_.sceneFramebuffer->framebuffer,
				"SMAA.ScenePass");
			{
				if (showEnviromentMap_) {
					func_bindPipeline(*sky_linear_pipe);
					if (!func_bindVboIbo(*skyBox_)) return;
					for (auto& drawable : skyDQG.opaqueQueue_)
						func_draw(drawable, *sky_linear_pipe);
				}

				func_drawModelQueues(*mdl_linear_pipe, true, true, true);
			}
			func_endPass();
			recordSmaaPasses(cmd, frameBuffers[currentBuffer], width, height, true);
		}
		else
		{
			func_beginPass(mainPass_.renderPass, width, height, frameBuffers[currentBuffer], "MainPass");
			{
				if (showEnviromentMap_) {
					func_bindPipeline(*sky_pipe);
					if (!func_bindVboIbo(*skyBox_)) return;
					for (auto& drawable : skyDQG.opaqueQueue_)
						func_draw(drawable, *sky_pipe);
				}

				func_drawModelQueues(*mdl_pipe, true, true, true);
				drawUI(cmd);
			}
			func_endPass();
		}
	}
}

void VulkanGLTFSampleViewer::drawScene(int currentBuffer)
{
	VkCommandBufferBeginInfo cmdBufInfo = vks::initializers::commandBufferBeginInfo();
	VK_CHECK_RESULT(vkBeginCommandBuffer(drawCmdBuffers[currentBuffer], &cmdBufInfo));
	recordScenePasses(drawCmdBuffers[currentBuffer], currentBuffer);
	VK_CHECK_RESULT(vkEndCommandBuffer(drawCmdBuffers[currentBuffer]));
}
#endif

#pragma region render
void VulkanGLTFSampleViewer::updateScene()
{
	TIMEPROFILE_FUNCTION_AUTO();
	if (!paused) animationTime_ += timerSpeed * frameTimer;
	if (userCamera_) userCamera_->setFrameIndex(rgFrameIndex_);
	if (lightMgr_) lightMgr_->setFrameIndex(rgFrameIndex_);
	if (enviroment_) enviroment_->setFrameIndex(rgFrameIndex_);
	if (skyBox_) skyBox_->setFrameIndex(rgFrameIndex_);
	for (auto& modelHandle : sceneModels_) {
		if (!modelHandle) continue;
		modelHandle->setFrameIndex(rgFrameIndex_);
		modelHandle->setAnimationTime(animationTime_);
	}

	userCamera_->uploadParams2Gpu();
	lightMgr_->uploadParams2Gpu();
	enviroment_->uploadParams2Gpu();
}
void VulkanGLTFSampleViewer::myRrenderFrame()
{
	TIMEPROFILE_FUNCTION_AUTO();
	if (!rgGraph_) initRenderGraph();

	auto& currentRunnable = rgRunnables_[rgFrameIndex_];
	if (!currentRunnable) {
		destroyRenderGraph();
		initRenderGraph();
		if (!rgRunnables_[rgFrameIndex_]) return;
	}

	// ImGui 可能在 update() 里重建内部缓冲，先等 flight 槽位回收，避免缓冲仍在 GPU 使用期被销毁。
	//if (settings.overlay && (ui.updateTimer - frameTimer < 0.0f)) {
		waitRenderGraphRunnablesIdle();
	//}

	updateOverlay();

	updateScene();

	renderWithRenderGraph();
}

void VulkanGLTFSampleViewer::render()
{
	if (!prepared)
		return;
	myRrenderFrame();
}
#pragma endregion

#pragma region renderGraph
VkSemaphore VulkanGLTFSampleViewer::selectAcquireSemaphore()
{
	if (rgAcquireSemaphores_[0] == VK_NULL_HANDLE) return semaphores.presentComplete;
	return rgAcquireSemaphores_[rgFrameIndex_];
}

void VulkanGLTFSampleViewer::createRenderGraphSyncObjects()
{
	if (rgAcquireSemaphores_[0] != VK_NULL_HANDLE) return;

	VkSemaphoreCreateInfo createInfo{ VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
	for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
		VK_CHECK_RESULT(vkCreateSemaphore(device, &createInfo, nullptr, &rgAcquireSemaphores_[i]));
	}
}

void VulkanGLTFSampleViewer::destroyRenderGraphSyncObjects()
{
	for (auto& sem : rgAcquireSemaphores_) {
		vkSafeDestroySemaphore(device, sem, nullptr);
	}
	rgFrameSubmitted_.fill(false);
	rgFrameIndex_ = 0;
}

void VulkanGLTFSampleViewer::waitRenderGraphRunnablesIdle()
{
	for (auto& runnable : rgRunnables_) {
		if (!runnable) continue;
		VK_CHECK_RESULT(runnable->getFence().wait(UINT64_MAX));
	}
}

void VulkanGLTFSampleViewer::recordRenderGraphShadowPass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.ShadowPass");
	std::vector<SceneDrawBatch> sceneBatches;
	buildSceneDrawBatches(sceneBatches);
	recordShadowCasterPass(cmd, sceneBatches);
}

void VulkanGLTFSampleViewer::recordRenderGraphOpaquePass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.OpaquePass");
	if (!hasTransmission_ || !rgTransmissionFramebuffer_) return;

	defaultClearColor = { { 0.886f, 0.886f, 0.886f, 1.0f } };
	auto clearValues = buildMainPassClearValues(isMSAAEnabled(), defaultClearColor);

	std::vector<SceneDrawBatch> sceneBatches;
	buildSceneDrawBatches(sceneBatches);
	for (auto& batch : sceneBatches) {
		batch.drawables.sortTransparentQueueByDepth();
		batch.drawables.sortTransmissionQueueByDepth();
	}
	DrawableQueueGroup skyDQG;
	skyBox_->getDrawableQueueGroup(skyDQG, *userCamera_);

	VkViewport viewport = vks::initializers::viewport((float)width, (float)height, 0.0f, 1.0f);
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	const VkRect2D scissor = vks::initializers::rect2D(width, height, 0, 0);
	vkCmdSetScissor(cmd, 0, 1, &scissor);

	std::array<VkDescriptorSet, 3> descriptorSets = {
		enviroment_->getDescriptorSet(),
		userCamera_->getDescriptorSet(),
		lightMgr_->getDescriptorSet()
	};
	auto func_bindVboIbo = [&](AnimatedModel& mdl) -> bool {
		const Geometry* geometry = mdl.geometry_.get();
		if (!geometry) return false;
		VkDeviceSize offsets[1] = { 0 };
		vkCmdBindVertexBuffers(cmd, 0, 1, &geometry->vertexBuffer.buffer, offsets);
		vkCmdBindIndexBuffer(cmd, geometry->indexBuffer.buffer, 0, VK_INDEX_TYPE_UINT32);
		return true;
	};
	const auto linearConstant = constantValue_.withToneMap(TONEMAP_LINEAR);
	const auto* mdl_linear_pipe = pipelineMgr_->findModelPipeline(linearConstant, modelShaderMacros_);
	const auto* sky_linear_pipe = pipelineMgr_->findSkyboxPipeline(linearConstant, skyboxShaderMacros_);
	if (!mdl_linear_pipe || !sky_linear_pipe) return;

	const uint32_t frameIndex = rgFrameIndex_;
	const bool useGpuDrivenOpaque =
		gpuDrivenEnabled_ &&
		gpuDrivenResources_ &&
		gpuDrivenResources_->isReady() &&
		gpuDrivenResources_->hasDrawableInstances(frameIndex);

	auto func_bindPipeline = [&](const GLTFPipelineSet& mpipe) {
		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, wireframe_ ? mpipe.wireframe : mpipe.solid);
		vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mpipe.layout, ENVIROMENT_SET, descriptorSets.size(), descriptorSets.data(), 0, nullptr);
	};
	auto func_drawWithLabel = [&](Drawable& drawable, const GLTFPipelineSet& mpipe, const std::string& drawLabel) {
		if (debugLabel_) debugLabel_->beginCmdLabel(cmd, drawLabel);
		drawable.draw(cmd, mpipe.layout);
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
	};
	auto func_drawModelQueues = [&](const GLTFPipelineSet& mpipe) {
		func_bindPipeline(mpipe);
		for (size_t batchIndex = 0; batchIndex < sceneBatches.size(); ++batchIndex) {
			auto& batch = sceneBatches[batchIndex];
			if (!batch.model) continue;
			if (!func_bindVboIbo(*batch.model)) continue;

			const bool drawOpaqueInLegacy = (!useGpuDrivenOpaque) || batch.model->hasSkin();
			const std::string modelName = batch.model->debugName_.empty()
				? ("Model." + std::to_string(batchIndex))
				: batch.model->debugName_;

			if (drawOpaqueInLegacy) {
				for (size_t drawIndex = 0; drawIndex < batch.drawables.opaqueQueue_.size(); ++drawIndex) {
					Drawable& drawable = batch.drawables.opaqueQueue_[drawIndex];
					const std::string label = vks::StringHelper::strFormat("RGOpaquePass.Draw.%s.Opaque.%zu", modelName.c_str(), drawIndex);
					func_drawWithLabel(drawable, mpipe, label);
				}
			}

			for (size_t drawIndex = 0; drawIndex < batch.drawables.transparentQueue_.size(); ++drawIndex) {
				Drawable& drawable = batch.drawables.transparentQueue_[drawIndex];
				const std::string label = vks::StringHelper::strFormat("RGOpaquePass.Draw.%s.Transparent.%zu", modelName.c_str(), drawIndex);
				func_drawWithLabel(drawable, mpipe, label);
			}
		}
	};

	if (useGpuDrivenOpaque) {
		VkBuffer indirectBuffer = gpuDrivenResources_->getMainIndirectCmdBuffer(frameIndex);
		VkBuffer drawCountBuffer = gpuDrivenResources_->getMainDrawCountBuffer(frameIndex);
		if (indirectBuffer && drawCountBuffer) {
			std::array<VkBufferMemoryBarrier, 2> barriers{};
			barriers[0] = vks::initializers::bufferMemoryBarrier();
			barriers[0].srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
			barriers[0].dstAccessMask = VK_ACCESS_INDIRECT_COMMAND_READ_BIT;
			barriers[0].buffer = indirectBuffer;
			barriers[0].offset = 0;
			barriers[0].size = VK_WHOLE_SIZE;

			barriers[1] = vks::initializers::bufferMemoryBarrier();
			barriers[1].srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
			barriers[1].dstAccessMask = VK_ACCESS_INDIRECT_COMMAND_READ_BIT;
			barriers[1].buffer = drawCountBuffer;
			barriers[1].offset = 0;
			barriers[1].size = VK_WHOLE_SIZE;

			vkCmdPipelineBarrier(
				cmd,
				VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
				VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT,
				0,
				0, nullptr,
				static_cast<uint32_t>(barriers.size()), barriers.data(),
				0, nullptr);
		}
	}

	VkRenderPassBeginInfo renderPassBeginInfo = vks::initializers::renderPassBeginInfo();
	renderPassBeginInfo.renderPass = rgTransmissionFramebuffer_->renderPass;
	renderPassBeginInfo.renderArea.offset = { 0, 0 };
	renderPassBeginInfo.renderArea.extent = { rgTransmissionFramebuffer_->width, rgTransmissionFramebuffer_->height };
	renderPassBeginInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
	renderPassBeginInfo.pClearValues = clearValues.data();
	renderPassBeginInfo.framebuffer = rgTransmissionFramebuffer_->framebuffer;

	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "RGOpaquePass");
	vkCmdBeginRenderPass(cmd, &renderPassBeginInfo, VK_SUBPASS_CONTENTS_INLINE);
	{
		if (showEnviromentMap_) {
			func_bindPipeline(*sky_linear_pipe);
			if (func_bindVboIbo(*skyBox_)) {
				for (size_t drawIndex = 0; drawIndex < skyDQG.opaqueQueue_.size(); ++drawIndex) {
					Drawable& drawable = skyDQG.opaqueQueue_[drawIndex];
					const std::string label = vks::StringHelper::strFormat("RGOpaquePass.Draw.Skybox.Opaque.%zu", drawIndex);
					func_drawWithLabel(drawable, *sky_linear_pipe, label);
				}
			}
		}

		if (useGpuDrivenOpaque) {
			VkDescriptorSet gdrDescriptorSet = gpuDrivenResources_->getGraphicsDescriptorSet(frameIndex);
			VkPipeline gdrPipeline = gpuDrivenResources_->getGraphicsPipeline(wireframe_, true);
			VkBuffer indirectBuffer = gpuDrivenResources_->getMainIndirectCmdBuffer(frameIndex);
			VkBuffer drawCountBuffer = gpuDrivenResources_->getMainDrawCountBuffer(frameIndex);
			const uint32_t maxDrawCount = gpuDrivenResources_->getMainMaxDrawCount(frameIndex);
			if (gdrDescriptorSet && gdrPipeline && indirectBuffer && drawCountBuffer && maxDrawCount > 0) {
				std::array<VkDescriptorSet, 4> gdrDescriptorSets = {
					enviroment_->getDescriptorSet(),
					userCamera_->getDescriptorSet(),
					lightMgr_->getDescriptorSet(),
					gdrDescriptorSet
				};
				vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, gdrPipeline);
				vkCmdBindDescriptorSets(
					cmd,
					VK_PIPELINE_BIND_POINT_GRAPHICS,
					gpuDrivenResources_->getGraphicsPipelineLayout(),
					ENVIROMENT_SET,
					static_cast<uint32_t>(gdrDescriptorSets.size()),
					gdrDescriptorSets.data(),
					0,
					nullptr);
				if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "RGOpaquePass.Draw.GpuDrivenIndirectCount");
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

		func_drawModelQueues(*mdl_linear_pipe);
	}
	vkCmdEndRenderPass(cmd);
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordRenderGraphMainGpuCullPass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.MainGpuCullPass");
	if (!gpuDrivenEnabled_ || !gpuDrivenResources_ || !gpuDrivenResources_->isReady()) return;

	const uint32_t frameIndex = rgFrameIndex_;
	const uint32_t instanceCount = gpuDrivenResources_->getInstanceCount(frameIndex);
	const uint32_t maxDrawCount = gpuDrivenResources_->getMainMaxDrawCount(frameIndex);
	if (maxDrawCount == 0) return;

	VkDescriptorSet computeDescriptorSet = gpuDrivenResources_->getMainComputeDescriptorSet(frameIndex);
	if (!computeDescriptorSet) return;
	clearDrawCountBufferForCompute(cmd, gpuDrivenResources_->getMainDrawCountBuffer(frameIndex));

	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "RGMainGpuCullPass");
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, gpuDrivenResources_->getComputePipeline());
	vkCmdBindDescriptorSets(
		cmd,
		VK_PIPELINE_BIND_POINT_COMPUTE,
		gpuDrivenResources_->getComputePipelineLayout(),
		0,
		1,
		&computeDescriptorSet,
		0,
		nullptr);

	GpuCullPushConstants pushConstants{};
	pushConstants.instanceCount = instanceCount;
	pushConstants.maxDrawCount = maxDrawCount;
	buildMainCullPlanes(pushConstants.frustumPlanes);
	vkCmdPushConstants(
		cmd,
		gpuDrivenResources_->getComputePipelineLayout(),
		VK_SHADER_STAGE_COMPUTE_BIT,
		0,
		sizeof(GpuCullPushConstants),
		&pushConstants);

	const uint32_t groupSizeX = 64u;
	const uint32_t groupCountX = (std::max(instanceCount, 1u) + groupSizeX - 1u) / groupSizeX;
	vkCmdDispatch(cmd, groupCountX, 1u, 1u);
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordRenderGraphShadowGpuCullPass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.ShadowGpuCullPass");
	if (!gpuDrivenEnabled_ || !gpuDrivenResources_ || !gpuDrivenResources_->isReady()) return;

	const uint32_t frameIndex = rgFrameIndex_;
	const uint32_t instanceCount = gpuDrivenResources_->getInstanceCount(frameIndex);
	const uint32_t maxDrawCount = gpuDrivenResources_->getShadowMaxDrawCount(frameIndex);
	if (maxDrawCount == 0) return;

	VkDescriptorSet computeDescriptorSet = gpuDrivenResources_->getShadowComputeDescriptorSet(frameIndex);
	if (!computeDescriptorSet) return;
	clearDrawCountBufferForCompute(cmd, gpuDrivenResources_->getShadowDrawCountBuffer(frameIndex));

	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "RGShadowGpuCullPass");
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, gpuDrivenResources_->getComputePipeline());
	vkCmdBindDescriptorSets(
		cmd,
		VK_PIPELINE_BIND_POINT_COMPUTE,
		gpuDrivenResources_->getComputePipelineLayout(),
		0,
		1,
		&computeDescriptorSet,
		0,
		nullptr);

	GpuCullPushConstants pushConstants{};
	pushConstants.instanceCount = instanceCount;
	pushConstants.maxDrawCount = maxDrawCount;
	updateShadowCamera();
	buildShadowCullPlanes(pushConstants.frustumPlanes);
	vkCmdPushConstants(
		cmd,
		gpuDrivenResources_->getComputePipelineLayout(),
		VK_SHADER_STAGE_COMPUTE_BIT,
		0,
		sizeof(GpuCullPushConstants),
		&pushConstants);

	const uint32_t groupSizeX = 64u;
	const uint32_t groupCountX = (std::max(instanceCount, 1u) + groupSizeX - 1u) / groupSizeX;
	vkCmdDispatch(cmd, groupCountX, 1u, 1u);
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::buildMainCullPlanes(std::array<glm::vec4, 6>& outPlanes) const
{
	if (!userCamera_) {
		outPlanes.fill(glm::vec4(0.0f));
		return;
	}
	extractFrustumPlanesFromMatrix(userCamera_->getViewProjectionMatrix(), outPlanes);
}

void VulkanGLTFSampleViewer::buildShadowCullPlanes(std::array<glm::vec4, 6>& outPlanes) const
{
	if (!lightMgr_) {
		outPlanes.fill(glm::vec4(0.0f));
		return;
	}
	const uint32_t cascadeCount = std::clamp(shadowPass_.cascadeCount, 1u, uint32_t(SHADOW_CASCADE_MAX));
	const uint32_t cascadeIndex = cascadeCount - 1u;
	extractFrustumPlanesFromMatrix(lightMgr_->params.u_ShadowViewProjection[cascadeIndex], outPlanes);
}

bool VulkanGLTFSampleViewer::ensurePureMainScenePipelines(uint32_t passIndex)
{
	if (!pipelineMgr_ || !shaderMgr_ || !enviroment_ || !cameraFac_ || !lightMgr_ || !mtlFac_ || !model_) return false;
	if (!rgMainScenePurePass_) return false;

	VkRenderPass renderPass = rgMainScenePurePass_->getRenderPass(passIndex);
	if (!renderPass) return false;
	// 纯 CRG 调试阶段强制重建，避免命中旧 render pass 版本的管线缓存。
	pipelineMgr_->destroy();

	GLTFPipelineConfig cfg;
	cfg.device = device;
	cfg.renderPass = renderPass;
	cfg.pipelineCache = pipelineCache;
	cfg.sampleCount = sampleCount_;
	cfg.fillModeNonSolid = (deviceFeatures.fillModeNonSolid == VK_TRUE);
	cfg.descriptorSetLayouts = {
		enviroment_->descriptorSetLayout,
		cameraFac_->descriptorSetLayout,
		lightMgr_->descriptorSetLayout,
		mtlFac_->getDescriptorSetLayout()
	};
	cfg.vertexAttributes = model_->getVertexAttributesDesc();
	cfg.vertexStride = sizeof(Vertex);
	cfg.shaderDir = getSampleShadersPath();
	cfg.modelVertexShader = modelShaderName_.vertex;
	cfg.modelFragmentShader = modelShaderName_.pixel;
	cfg.skyVertexShader = skyboxShaderName_.vertex;
	cfg.skyFragmentShader = skyboxShaderName_.pixel;
	cfg.modelMacros = modelShaderMacros_;
	cfg.skyboxMacros = skyboxShaderMacros_;
	shaderMgr_->configure(device, cfg.shaderDir);
	cfg.loadShader = [this](const std::string& shaderName, const ShaderMacros& macros) {
		return shaderMgr_->loadShaderStage(shaderName, macros);
	};

	if (!pipelineMgr_->configure(cfg)) return false;
	if (!pipelineMgr_->ensureModelPipeline(constantValue_, cfg.modelMacros)) return false;
	const auto linearConstant = constantValue_.withToneMap(TONEMAP_LINEAR);
	if (!pipelineMgr_->ensureModelPipeline(linearConstant, cfg.modelMacros)) return false;
	if (!pipelineMgr_->ensureSkyboxPipeline(constantValue_, cfg.skyboxMacros)) return false;
	if (!pipelineMgr_->ensureSkyboxPipeline(linearConstant, cfg.skyboxMacros)) return false;

	rgMainScenePurePipelinePass_ = renderPass;
	return true;
}

bool VulkanGLTFSampleViewer::ensurePureUiPipeline(uint32_t resolvePassIndex)
{
#if !GLTF_RG_USE_PURE_MAINSCENE_PASS
	(void)resolvePassIndex;
	return true;
#else
	if (!rgSmaaResolvePurePass_) return false;
	const VkRenderPass renderPass = rgSmaaResolvePurePass_->getRenderPass(resolvePassIndex);
	if (renderPass == VK_NULL_HANDLE) return false;
	if (rgPureUiPipelinePass_ == renderPass && ui.pipeline != VK_NULL_HANDLE && ui.pipelineLayout != VK_NULL_HANDLE) return true;

	// UI 的 pipeline 与 render pass 强绑定，pure 路径必须针对 Resolve pass 的 render pass 单独创建。
	vkSafeDestroyPipeline(device, ui.pipeline);
	vkSafeDestroyPipelineLayout(device, ui.pipelineLayout);
	ui.preparePipeline(pipelineCache, renderPass, swapChain.colorFormat, depthFormat);
	rgPureUiPipelinePass_ = renderPass;
	return true;
#endif
}

void VulkanGLTFSampleViewer::recordRenderGraphMainScenePassPure(VkCommandBuffer cmd, int passIndex)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.MainScenePass.Pure");
	if (!ensurePureMainScenePipelines(uint32_t(passIndex))) return;
	if (!lightMgr_) return;
	const bool useSmaaPass = smaaEnabled_ && smaaPass_.isReady;

	{
		// 纯 CRG 路径下在主通道绘制前强制刷新光照描述符，避免阴影绑定在切换流程中遗漏更新。
		const bool useVsm = (constantValue_.shadowMode() == SHADOW_MODE_VSM);
		const VkImageView shadowView = useVsm ? shadowPass_.momentsArrayView : shadowPass_.depthArrayView;
		const VkImageLayout shadowLayout = useVsm
			? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
			: VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
		if (shadowView != VK_NULL_HANDLE && shadowPass_.depthSampler != VK_NULL_HANDLE) {
			lightMgr_->setShadowMap(shadowView, shadowPass_.depthSampler, shadowLayout);
		}
		std::vector<VkWriteDescriptorSet> writeDescriptorSet;
		lightMgr_->uploadDescriptorSet2Gpu(writeDescriptorSet);
		if (!writeDescriptorSet.empty()) {
			vkUpdateDescriptorSets(device, static_cast<uint32_t>(writeDescriptorSet.size()), writeDescriptorSet.data(), 0, nullptr);
		}
	}

	std::vector<SceneDrawBatch> sceneBatches;
	buildSceneDrawBatches(sceneBatches);
	for (auto& batch : sceneBatches) {
		batch.drawables.sortTransparentQueueByDepth();
		batch.drawables.sortTransmissionQueueByDepth();
	}

	DrawableQueueGroup skyDQG;
	skyBox_->getDrawableQueueGroup(skyDQG, *userCamera_);

	const VkViewport viewport = vks::initializers::viewport((float)width, (float)height, 0.0f, 1.0f);
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	const VkRect2D scissor = vks::initializers::rect2D(width, height, 0, 0);
	vkCmdSetScissor(cmd, 0, 1, &scissor);

	std::array<VkDescriptorSet, 3> descriptorSets = {
		enviroment_->getDescriptorSet(),
		userCamera_->getDescriptorSet(),
		lightMgr_->getDescriptorSet()
	};

	auto func_bindVboIbo = [&](AnimatedModel& mdl) -> bool {
		const Geometry* geometry = mdl.geometry_.get();
		if (!geometry) return false;
		VkDeviceSize offsets[1] = { 0 };
		vkCmdBindVertexBuffers(cmd, 0, 1, &geometry->vertexBuffer.buffer, offsets);
		vkCmdBindIndexBuffer(cmd, geometry->indexBuffer.buffer, 0, VK_INDEX_TYPE_UINT32);
		return true;
	};

	const auto linearConstant = constantValue_.withToneMap(TONEMAP_LINEAR);
	const auto* mdlPipe = pipelineMgr_->findModelPipeline(useSmaaPass ? linearConstant : constantValue_, modelShaderMacros_);
	const auto* skyPipe = pipelineMgr_->findSkyboxPipeline(useSmaaPass ? linearConstant : constantValue_, skyboxShaderMacros_);
	if (!mdlPipe) return;
	if (!skyPipe) return;

	const uint32_t frameIndex = rgFrameIndex_;
#if GLTF_RG_USE_PURE_MAINSCENE_PASS
	// pure+CRG 当前仅主通道与 SMAA 走纯 render pass。
	// GDR 图形管线仍绑定 legacy MainScene.RenderPass，若在 pure pass 内直接绘制会触发 render pass 兼容性 VUID。
	// 在完成 GDR pure pipeline 迁移前，这里先固定回退 legacy 绘制路径。
	const bool useGpuDrivenOpaque = false;
#else
	const bool useGpuDrivenOpaque =
		gpuDrivenEnabled_ &&
		gpuDrivenResources_ &&
		gpuDrivenResources_->isReady() &&
		gpuDrivenResources_->hasDrawableInstances(frameIndex);
#endif

	auto func_bindPipeline = [&](const GLTFPipelineSet& mpipe) {
		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, wireframe_ ? mpipe.wireframe : mpipe.solid);
		vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mpipe.layout, ENVIROMENT_SET, descriptorSets.size(), descriptorSets.data(), 0, nullptr);
	};
	auto func_drawWithLabel = [&](Drawable& drawable, const GLTFPipelineSet& mpipe, const std::string& drawLabel) {
		if (debugLabel_) debugLabel_->beginCmdLabel(cmd, drawLabel);
		drawable.draw(cmd, mpipe.layout);
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
	};

	const std::string caption = vks::StringHelper::strFormat("RGMainPass.PureCRG.%d", passIndex);
	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, caption);

	if (showEnviromentMap_) {
		func_bindPipeline(*skyPipe);
		if (func_bindVboIbo(*skyBox_)) {
			for (size_t drawIndex = 0; drawIndex < skyDQG.opaqueQueue_.size(); ++drawIndex) {
				Drawable& drawable = skyDQG.opaqueQueue_[drawIndex];
				const std::string label = vks::StringHelper::strFormat("%s.Draw.Skybox.Opaque.%zu", caption.c_str(), drawIndex);
				func_drawWithLabel(drawable, *skyPipe, label);
			}
		}
	}

	if (useGpuDrivenOpaque) {
		VkDescriptorSet gdrDescriptorSet = gpuDrivenResources_->getGraphicsDescriptorSet(frameIndex);
		VkPipeline gdrPipeline = gpuDrivenResources_->getGraphicsPipeline(wireframe_, useSmaaPass);
		VkBuffer indirectBuffer = gpuDrivenResources_->getMainIndirectCmdBuffer(frameIndex);
		VkBuffer drawCountBuffer = gpuDrivenResources_->getMainDrawCountBuffer(frameIndex);
		const uint32_t maxDrawCount = gpuDrivenResources_->getMainMaxDrawCount(frameIndex);
		if (gdrDescriptorSet && gdrPipeline && indirectBuffer && drawCountBuffer && maxDrawCount > 0) {
			std::array<VkDescriptorSet, 4> gdrDescriptorSets = {
				enviroment_->getDescriptorSet(),
				userCamera_->getDescriptorSet(),
				lightMgr_->getDescriptorSet(),
				gdrDescriptorSet
			};
			vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, gdrPipeline);
			vkCmdBindDescriptorSets(
				cmd,
				VK_PIPELINE_BIND_POINT_GRAPHICS,
				gpuDrivenResources_->getGraphicsPipelineLayout(),
				ENVIROMENT_SET,
				static_cast<uint32_t>(gdrDescriptorSets.size()),
				gdrDescriptorSets.data(),
				0,
				nullptr);
			if (debugLabel_) debugLabel_->beginCmdLabel(cmd, vks::StringHelper::strFormat("%s.Draw.GpuDrivenIndirectCount", caption.c_str()));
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

	func_bindPipeline(*mdlPipe);
	for (size_t batchIndex = 0; batchIndex < sceneBatches.size(); ++batchIndex) {
		auto& batch = sceneBatches[batchIndex];
		if (!batch.model) continue;
		if (!func_bindVboIbo(*batch.model)) continue;
		const std::string modelName = batch.model->debugName_.empty()
			? ("Model." + std::to_string(batchIndex))
			: batch.model->debugName_;
		const bool drawOpaqueInLegacy = (!useGpuDrivenOpaque) || batch.model->hasSkin();
		if (drawOpaqueInLegacy) {
			for (size_t drawIndex = 0; drawIndex < batch.drawables.opaqueQueue_.size(); ++drawIndex) {
				Drawable& drawable = batch.drawables.opaqueQueue_[drawIndex];
				const std::string label = vks::StringHelper::strFormat("%s.Draw.%s.Opaque.%zu", caption.c_str(), modelName.c_str(), drawIndex);
				func_drawWithLabel(drawable, *mdlPipe, label);
			}
		}
		for (size_t drawIndex = 0; drawIndex < batch.drawables.transmissionQueue_.size(); ++drawIndex) {
			Drawable& drawable = batch.drawables.transmissionQueue_[drawIndex];
			const std::string label = vks::StringHelper::strFormat("%s.Draw.%s.Transmission.%zu", caption.c_str(), modelName.c_str(), drawIndex);
			func_drawWithLabel(drawable, *mdlPipe, label);
		}
		for (size_t drawIndex = 0; drawIndex < batch.drawables.transparentQueue_.size(); ++drawIndex) {
			Drawable& drawable = batch.drawables.transparentQueue_[drawIndex];
			const std::string label = vks::StringHelper::strFormat("%s.Draw.%s.Transparent.%zu", caption.c_str(), modelName.c_str(), drawIndex);
			func_drawWithLabel(drawable, *mdlPipe, label);
		}
	}

	// 纯 CRG 验证路径下，UI 仍绑定 mainPass_ 对应的 uiRenderPass。
	// 若在这里直接绘制会触发 render pass 兼容性错误，先禁用，等后续将 UI 也迁移到 CRG pass。
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordRenderGraphMainScenePass(VkCommandBuffer cmd, int currentBufferIn)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.MainScenePass");
	defaultClearColor = { { 0.886f, 0.886f, 0.886f, 1.0f } };
	auto clearValues = buildMainPassClearValues(isMSAAEnabled(), defaultClearColor);

	std::vector<SceneDrawBatch> sceneBatches;
	buildSceneDrawBatches(sceneBatches);
	for (auto& batch : sceneBatches) {
		batch.drawables.sortTransparentQueueByDepth();
		batch.drawables.sortTransmissionQueueByDepth();
	}
	DrawableQueueGroup skyDQG;
	skyBox_->getDrawableQueueGroup(skyDQG, *userCamera_);

	const VkViewport viewport = vks::initializers::viewport((float)width, (float)height, 0.0f, 1.0f);
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	const VkRect2D scissor = vks::initializers::rect2D(width, height, 0, 0);
	vkCmdSetScissor(cmd, 0, 1, &scissor);

	std::array<VkDescriptorSet, 3> descriptorSets = {
		enviroment_->getDescriptorSet(),
		userCamera_->getDescriptorSet(),
		lightMgr_->getDescriptorSet()
	};
	auto func_bindVboIbo = [&](AnimatedModel& mdl) -> bool {
		const Geometry* geometry = mdl.geometry_.get();
		if (!geometry) return false;
		VkDeviceSize offsets[1] = { 0 };
		vkCmdBindVertexBuffers(cmd, 0, 1, &geometry->vertexBuffer.buffer, offsets);
		vkCmdBindIndexBuffer(cmd, geometry->indexBuffer.buffer, 0, VK_INDEX_TYPE_UINT32);
		return true;
	};
	const auto* mdl_pipe = pipelineMgr_->findModelPipeline(constantValue_, modelShaderMacros_);
	const auto linearConstant = constantValue_.withToneMap(TONEMAP_LINEAR);
	const auto* mdl_linear_pipe = pipelineMgr_->findModelPipeline(linearConstant, modelShaderMacros_);
	const auto* sky_pipe = pipelineMgr_->findSkyboxPipeline(constantValue_, skyboxShaderMacros_);
	const auto* sky_linear_pipe = pipelineMgr_->findSkyboxPipeline(linearConstant, skyboxShaderMacros_);
	if (!mdl_pipe || !mdl_linear_pipe || !sky_pipe || !sky_linear_pipe) return;
#if GLTF_RG_USE_PURE_MAINSCENE_PASS
	const bool useSmaaPass = false;
#else
	const bool useSmaaPass = smaaEnabled_ && smaaPass_.isReady;
#endif
	const GLTFPipelineSet* activeMdlPipe = useSmaaPass ? mdl_linear_pipe : mdl_pipe;
	const GLTFPipelineSet* activeSkyPipe = useSmaaPass ? sky_linear_pipe : sky_pipe;
	const uint32_t frameIndex = rgFrameIndex_;
	const bool useGpuDrivenOpaque =
		gpuDrivenEnabled_ &&
		gpuDrivenResources_ &&
		gpuDrivenResources_->isReady() &&
		gpuDrivenResources_->hasDrawableInstances(frameIndex);

	auto func_bindPipeline = [&](const GLTFPipelineSet& mpipe) {
		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, wireframe_ ? mpipe.wireframe : mpipe.solid);
		vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mpipe.layout, ENVIROMENT_SET, descriptorSets.size(), descriptorSets.data(), 0, nullptr);
	};
	auto func_drawWithLabel = [&](Drawable& drawable, const GLTFPipelineSet& mpipe, const std::string& drawLabel) {
		if (debugLabel_) debugLabel_->beginCmdLabel(cmd, drawLabel);
		drawable.draw(cmd, mpipe.layout);
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
	};

	auto recordMainScene = [&](VkRenderPass targetPass, VkFramebuffer targetFb, const std::string& caption, bool withOverlay) {
		VkRenderPassBeginInfo renderPassBeginInfo = vks::initializers::renderPassBeginInfo();
		renderPassBeginInfo.renderPass = targetPass;
		renderPassBeginInfo.renderArea.offset = { 0, 0 };
		renderPassBeginInfo.renderArea.extent = { width, height };
		renderPassBeginInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
		renderPassBeginInfo.pClearValues = clearValues.data();
		renderPassBeginInfo.framebuffer = targetFb;

		if (debugLabel_) debugLabel_->beginCmdLabel(cmd, caption);
		vkCmdBeginRenderPass(cmd, &renderPassBeginInfo, VK_SUBPASS_CONTENTS_INLINE);
		{
			if (showEnviromentMap_) {
				func_bindPipeline(*activeSkyPipe);
				if (!func_bindVboIbo(*skyBox_)) return;
				for (size_t drawIndex = 0; drawIndex < skyDQG.opaqueQueue_.size(); ++drawIndex) {
					Drawable& drawable = skyDQG.opaqueQueue_[drawIndex];
					const std::string label = vks::StringHelper::strFormat("%s.Draw.Skybox.Opaque.%zu", caption.c_str(), drawIndex);
					func_drawWithLabel(drawable, *activeSkyPipe, label);
				}
			}

			if (useGpuDrivenOpaque) {
				VkDescriptorSet gdrDescriptorSet = gpuDrivenResources_->getGraphicsDescriptorSet(frameIndex);
				VkPipeline gdrPipeline = gpuDrivenResources_->getGraphicsPipeline(wireframe_, useSmaaPass);
				VkBuffer indirectBuffer = gpuDrivenResources_->getMainIndirectCmdBuffer(frameIndex);
				VkBuffer drawCountBuffer = gpuDrivenResources_->getMainDrawCountBuffer(frameIndex);
				const uint32_t maxDrawCount = gpuDrivenResources_->getMainMaxDrawCount(frameIndex);
				if (gdrDescriptorSet && gdrPipeline && indirectBuffer && drawCountBuffer && maxDrawCount > 0) {
					std::array<VkDescriptorSet, 4> gdrDescriptorSets = {
						enviroment_->getDescriptorSet(),
						userCamera_->getDescriptorSet(),
						lightMgr_->getDescriptorSet(),
						gdrDescriptorSet
					};
					vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, gdrPipeline);
					vkCmdBindDescriptorSets(
						cmd,
						VK_PIPELINE_BIND_POINT_GRAPHICS,
						gpuDrivenResources_->getGraphicsPipelineLayout(),
						ENVIROMENT_SET,
						static_cast<uint32_t>(gdrDescriptorSets.size()),
						gdrDescriptorSets.data(),
						0,
						nullptr);
					if (debugLabel_) debugLabel_->beginCmdLabel(cmd, vks::StringHelper::strFormat("%s.Draw.GpuDrivenIndirectCount", caption.c_str()));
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

			func_bindPipeline(*activeMdlPipe);
			for (size_t batchIndex = 0; batchIndex < sceneBatches.size(); ++batchIndex) {
				auto& batch = sceneBatches[batchIndex];
				if (!batch.model) continue;
				if (!func_bindVboIbo(*batch.model)) continue;
				const std::string modelName = batch.model->debugName_.empty()
					? ("Model." + std::to_string(batchIndex))
					: batch.model->debugName_;
				const bool drawOpaqueInLegacy = (!useGpuDrivenOpaque) || batch.model->hasSkin();
				if (drawOpaqueInLegacy) {
					for (size_t drawIndex = 0; drawIndex < batch.drawables.opaqueQueue_.size(); ++drawIndex) {
						Drawable& drawable = batch.drawables.opaqueQueue_[drawIndex];
						const std::string label = vks::StringHelper::strFormat("%s.Draw.%s.Opaque.%zu", caption.c_str(), modelName.c_str(), drawIndex);
						func_drawWithLabel(drawable, *activeMdlPipe, label);
					}
				}
#if !GLTF_RG_USE_PURE_MAINSCENE_PASS
				for (size_t drawIndex = 0; drawIndex < batch.drawables.transmissionQueue_.size(); ++drawIndex) {
					Drawable& drawable = batch.drawables.transmissionQueue_[drawIndex];
					const std::string label = vks::StringHelper::strFormat("%s.Draw.%s.Transmission.%zu", caption.c_str(), modelName.c_str(), drawIndex);
					func_drawWithLabel(drawable, *activeMdlPipe, label);
				}
				for (size_t drawIndex = 0; drawIndex < batch.drawables.transparentQueue_.size(); ++drawIndex) {
					Drawable& drawable = batch.drawables.transparentQueue_[drawIndex];
					const std::string label = vks::StringHelper::strFormat("%s.Draw.%s.Transparent.%zu", caption.c_str(), modelName.c_str(), drawIndex);
					func_drawWithLabel(drawable, *activeMdlPipe, label);
				}
#endif
			}
			if (withOverlay) drawUI(cmd);
		}
		vkCmdEndRenderPass(cmd);
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
	};

	if (useGpuDrivenOpaque) {
		VkBuffer indirectBuffer = gpuDrivenResources_->getMainIndirectCmdBuffer(frameIndex);
		VkBuffer drawCountBuffer = gpuDrivenResources_->getMainDrawCountBuffer(frameIndex);
		if (indirectBuffer && drawCountBuffer) {
			std::array<VkBufferMemoryBarrier, 2> barriers{};
			barriers[0] = vks::initializers::bufferMemoryBarrier();
			barriers[0].srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
			barriers[0].dstAccessMask = VK_ACCESS_INDIRECT_COMMAND_READ_BIT;
			barriers[0].buffer = indirectBuffer;
			barriers[0].offset = 0;
			barriers[0].size = VK_WHOLE_SIZE;

			barriers[1] = vks::initializers::bufferMemoryBarrier();
			barriers[1].srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
			barriers[1].dstAccessMask = VK_ACCESS_INDIRECT_COMMAND_READ_BIT;
			barriers[1].buffer = drawCountBuffer;
			barriers[1].offset = 0;
			barriers[1].size = VK_WHOLE_SIZE;

			vkCmdPipelineBarrier(
				cmd,
				VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
				VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT,
				0,
				0, nullptr,
				static_cast<uint32_t>(barriers.size()), barriers.data(),
				0, nullptr);
		}
	}

#if !GLTF_RG_USE_PURE_MAINSCENE_PASS
	if (useSmaaPass) {
		recordMainScene(
			smaaPass_.sceneFramebuffer->renderPass,
			smaaPass_.sceneFramebuffer->framebuffer,
			"RGMainSceneToSMAA",
			false);
		return;
	}
#endif
	recordMainScene(mainPass_.renderPass, frameBuffers[currentBufferIn], "RGMainPass", true);
}

void VulkanGLTFSampleViewer::recordRenderGraphSmaaEdgePass(VkCommandBuffer cmd, uint32_t passIndex)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.SMAA.EdgePass");
	const bool useSmaaPass = smaaEnabled_ && smaaPass_.isReady;
	if (!useSmaaPass) return;
#if GLTF_RG_USE_PURE_MAINSCENE_PASS
	(void)passIndex;
	if (!ensurePureSmaaPipelines(uint32_t(currentBuffer))) return;
	recordSmaaEdgePassPure(cmd, width, height);
#else
	(void)passIndex;
	recordSmaaEdgePass(cmd, width, height);
#endif
}

void VulkanGLTFSampleViewer::recordRenderGraphSmaaBlendPass(VkCommandBuffer cmd, uint32_t passIndex)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.SMAA.BlendPass");
	const bool useSmaaPass = smaaEnabled_ && smaaPass_.isReady;
	if (!useSmaaPass) return;
#if GLTF_RG_USE_PURE_MAINSCENE_PASS
	(void)passIndex;
	if (!ensurePureSmaaPipelines(uint32_t(currentBuffer))) return;
	recordSmaaBlendPassPure(cmd, width, height);
#else
	(void)passIndex;
	recordSmaaBlendPass(cmd, width, height);
#endif
}

void VulkanGLTFSampleViewer::recordRenderGraphSmaaResolvePass(VkCommandBuffer cmd, uint32_t passIndex, int currentBufferIn)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.SMAA.ResolvePass");
	const bool useSmaaPass = smaaEnabled_ && smaaPass_.isReady;
	if (!useSmaaPass) return;
#if GLTF_RG_USE_PURE_MAINSCENE_PASS
	(void)passIndex;
	(void)currentBufferIn;
	if (!ensurePureSmaaPipelines(uint32_t(currentBuffer))) return;
	if (!ensurePureUiPipeline(uint32_t(currentBuffer))) return;
	recordSmaaResolvePassPure(cmd, width, height, true);
#else
	(void)passIndex;
	recordSmaaResolvePass(cmd, frameBuffers[currentBufferIn], width, height, true);
#endif
}

void VulkanGLTFSampleViewer::initRenderGraph()
{
	if (rgGraph_) return;
	rgMainScenePurePass_ = nullptr;
	rgSmaaEdgePurePass_ = nullptr;
	rgSmaaBlendPurePass_ = nullptr;
	rgSmaaResolvePurePass_ = nullptr;
	rgMainScenePurePipelinePass_ = VK_NULL_HANDLE;
	rgPureUiPipelinePass_ = VK_NULL_HANDLE;
	rgResources_ = std::make_unique<crg::ResourceHandler>();
	rgContext_ = std::make_unique<crg::GraphContext>(
		device,
		pipelineCache,
		nullptr,
		deviceMemoryProperties,
		deviceProperties,
		false,
		vkGetDeviceProcAddr
	);
	rgGraph_ = std::make_unique<crg::FrameGraph>(*rgResources_, "GLTFSampleViewer");

#if GLTF_RG_USE_PURE_MAINSCENE_PASS
	// 纯 CRG 验证路径：只保留一个 MainScene pass（color + depth）。
	// 这里将 swapchain/depth 作为外部资源导入给 CRG，让 CRG 统一创建 framebuffer 并驱动 render pass 生命周期。
	crg::ImageViewIdArray rgSwapchainViews;
	for (uint32_t i = 0; i < uint32_t(swapChain.images.size()); ++i) {
		auto rgSwapImage = rgGraph_->createImage(crg::ImageData{
			vks::StringHelper::strFormat("RGSwapchainImage.%u", i),
			crg::ImageCreateFlags::eNone,
			crg::ImageType::e2D,
			crg::convert(swapChain.colorFormat),
			{ width, height, 1u },
			crg::ImageUsageFlags::eColorAttachment,
			1u,
			1u,
			crg::SampleCount::e1,
			crg::ImageTiling::eOptimal,
			crg::MemoryPropertyFlags::eDeviceLocal
		});
		rgResources_->importImage(rgSwapImage, swapChain.images[i]);
		auto rgSwapView = rgGraph_->createView(crg::ImageViewData{
			vks::StringHelper::strFormat("RGSwapchainView.%u", i),
			rgSwapImage,
			crg::ImageViewCreateFlags::eNone,
			crg::ImageViewType::e2D,
			crg::convert(swapChain.colorFormat),
			{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
		});
		rgSwapchainViews.push_back(rgSwapView);
	}
	if (rgSwapchainViews.empty()) return;

	auto rgMainDepthImage = rgGraph_->createImage(crg::ImageData{
		"RGMainDepthImage",
		crg::ImageCreateFlags::eNone,
		crg::ImageType::e2D,
		crg::convert(depthFormat),
		{ width, height, 1u },
		crg::ImageUsageFlags::eDepthStencilAttachment,
		1u,
		1u,
		crg::SampleCount::e1,
		crg::ImageTiling::eOptimal,
		crg::MemoryPropertyFlags::eDeviceLocal
	});
	rgResources_->importImage(rgMainDepthImage, depthStencil.image);
	const crg::ImageAspectFlags depthAspect = vks::tools::formatHasStencil(depthFormat)
		? crg::ImageAspectFlags::eDepthStencil
		: crg::ImageAspectFlags::eDepth;
	auto rgMainDepthView = rgGraph_->createView(crg::ImageViewData{
		"RGMainDepthView",
		rgMainDepthImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::convert(depthFormat),
		{ depthAspect, 0u, 1u, 0u, 1u }
	});

	auto rgShadowGpuCullTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGShadowGpuCullToken.Pure",
		crg::ImageCreateFlags::eNone,
		crg::ImageType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ 1u, 1u, 1u },
		crg::ImageUsageFlags::eTransferSrc | crg::ImageUsageFlags::eTransferDst | crg::ImageUsageFlags::eColorAttachment,
		1u,
		1u,
		crg::SampleCount::e1,
		crg::ImageTiling::eOptimal,
		crg::MemoryPropertyFlags::eDeviceLocal
	});
	auto rgShadowGpuCullTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGShadowGpuCullTokenView.Pure",
		rgShadowGpuCullTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});

	auto rgShadowTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGShadowToken.Pure",
		crg::ImageCreateFlags::eNone,
		crg::ImageType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ 1u, 1u, 1u },
		crg::ImageUsageFlags::eTransferSrc | crg::ImageUsageFlags::eTransferDst | crg::ImageUsageFlags::eColorAttachment,
		1u,
		1u,
		crg::SampleCount::e1,
		crg::ImageTiling::eOptimal,
		crg::MemoryPropertyFlags::eDeviceLocal
	});
	auto rgShadowTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGShadowTokenView.Pure",
		rgShadowTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});

	auto& shadowGpuCullPass = rgGraph_->createPass("ShadowGpuCullPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
	{
		auto pipeCallbacks = []()->crg::PipelineState {
			return crg::getPipelineState(crg::PipelineStageFlags::eComputeShader);
		};
		crg::RunnablePass::Callbacks callbacks{
			[](uint32_t) {},
			crg::RunnablePass::GetPipelineStateCallback(pipeCallbacks),
			[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t)
			{
				(void)rec;
				recordRenderGraphShadowGpuCullPass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	auto* shadowGpuCullDone = shadowGpuCullPass.addOutputTransferImage(rgShadowGpuCullTokenView);

	auto& shadowPass = rgGraph_->createPass("ShadowPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
	{
		auto pipeCallbacks = []()->crg::PipelineState {
			return crg::getPipelineState(crg::PipelineStageFlags::eColorAttachmentOutput);
		};
		crg::RunnablePass::Callbacks callbacks{
			[](uint32_t) {},
			crg::RunnablePass::GetPipelineStateCallback(pipeCallbacks),
			[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t)
			{
				(void)rec;
				recordRenderGraphShadowPass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	shadowPass.addInputTransfer(*shadowGpuCullDone);
	auto* shadowDone = shadowPass.addOutputTransferImage(rgShadowTokenView);
	const bool useSmaaPass = smaaEnabled_ && smaaPass_.isReady && smaaPass_.sceneFramebuffer;

	crg::ImageViewId rgSmaaSceneColorView{};
	crg::ImageViewId rgSmaaSceneDepthView{};
	crg::ImageViewId rgSmaaEdgeView{};
	crg::ImageViewId rgSmaaBlendView{};
	if (useSmaaPass) {
		auto rgSmaaSceneColorImage = rgGraph_->createImage(crg::ImageData{
			"RGSmaaSceneColor.Pure",
			crg::ImageCreateFlags::eNone,
			crg::ImageType::e2D,
			crg::convert(smaaPass_.sceneFramebuffer->attachments[0].format),
			{ width, height, 1u },
			crg::ImageUsageFlags::eColorAttachment | crg::ImageUsageFlags::eSampled,
			1u,
			1u,
			crg::SampleCount::e1,
			crg::ImageTiling::eOptimal,
			crg::MemoryPropertyFlags::eDeviceLocal
		});
		rgResources_->importImage(rgSmaaSceneColorImage, smaaPass_.sceneFramebuffer->attachments[0].image);
		rgSmaaSceneColorView = rgGraph_->createView(crg::ImageViewData{
			"RGSmaaSceneColorView.Pure",
			rgSmaaSceneColorImage,
			crg::ImageViewCreateFlags::eNone,
			crg::ImageViewType::e2D,
			crg::convert(smaaPass_.sceneFramebuffer->attachments[0].format),
			{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
		});

		auto rgSmaaSceneDepthImage = rgGraph_->createImage(crg::ImageData{
			"RGSmaaSceneDepth.Pure",
			crg::ImageCreateFlags::eNone,
			crg::ImageType::e2D,
			crg::convert(smaaPass_.sceneFramebuffer->attachments[1].format),
			{ width, height, 1u },
			crg::ImageUsageFlags::eDepthStencilAttachment | crg::ImageUsageFlags::eSampled,
			1u,
			1u,
			crg::SampleCount::e1,
			crg::ImageTiling::eOptimal,
			crg::MemoryPropertyFlags::eDeviceLocal
		});
		rgResources_->importImage(rgSmaaSceneDepthImage, smaaPass_.sceneFramebuffer->attachments[1].image);
		rgSmaaSceneDepthView = rgGraph_->createView(crg::ImageViewData{
			"RGSmaaSceneDepthView.Pure",
			rgSmaaSceneDepthImage,
			crg::ImageViewCreateFlags::eNone,
			crg::ImageViewType::e2D,
			crg::convert(smaaPass_.sceneFramebuffer->attachments[1].format),
			{ depthAspect, 0u, 1u, 0u, 1u }
		});

		auto rgSmaaEdgeImage = rgGraph_->createImage(crg::ImageData{
			"RGSmaaEdge.Pure",
			crg::ImageCreateFlags::eNone,
			crg::ImageType::e2D,
			crg::convert(smaaPass_.edgeFramebuffer->attachments[0].format),
			{ width, height, 1u },
			crg::ImageUsageFlags::eColorAttachment | crg::ImageUsageFlags::eSampled,
			1u,
			1u,
			crg::SampleCount::e1,
			crg::ImageTiling::eOptimal,
			crg::MemoryPropertyFlags::eDeviceLocal
		});
		rgResources_->importImage(rgSmaaEdgeImage, smaaPass_.edgeFramebuffer->attachments[0].image);
		rgSmaaEdgeView = rgGraph_->createView(crg::ImageViewData{
			"RGSmaaEdgeView.Pure",
			rgSmaaEdgeImage,
			crg::ImageViewCreateFlags::eNone,
			crg::ImageViewType::e2D,
			crg::convert(smaaPass_.edgeFramebuffer->attachments[0].format),
			{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
		});

		auto rgSmaaBlendImage = rgGraph_->createImage(crg::ImageData{
			"RGSmaaBlend.Pure",
			crg::ImageCreateFlags::eNone,
			crg::ImageType::e2D,
			crg::convert(smaaPass_.blendFramebuffer->attachments[0].format),
			{ width, height, 1u },
			crg::ImageUsageFlags::eColorAttachment | crg::ImageUsageFlags::eSampled,
			1u,
			1u,
			crg::SampleCount::e1,
			crg::ImageTiling::eOptimal,
			crg::MemoryPropertyFlags::eDeviceLocal
		});
		rgResources_->importImage(rgSmaaBlendImage, smaaPass_.blendFramebuffer->attachments[0].image);
		rgSmaaBlendView = rgGraph_->createView(crg::ImageViewData{
			"RGSmaaBlendView.Pure",
			rgSmaaBlendImage,
			crg::ImageViewCreateFlags::eNone,
			crg::ImageViewType::e2D,
			crg::convert(smaaPass_.blendFramebuffer->attachments[0].format),
			{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
		});
	}

	auto& mainScenePass = rgGraph_->createPass("MainScenePass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
	{
		auto callbacks = crg::RenderPass::Callbacks{
			[](uint32_t) {},
			[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t passIndex)
			{
				(void)rec;
				recordRenderGraphMainScenePassPure(cmd, int(passIndex));
			},
			crg::RenderPass::GetSubpassContentsCallback([]() { return VK_SUBPASS_CONTENTS_INLINE; }),
			crg::RenderPass::GetPassIndexCallback([this]() { return currentBuffer; })
		};
		const uint32_t passCount = std::max(1u, uint32_t(swapChain.images.size()));
		auto runnable = std::make_unique<crg::RenderPass>(
			pass,
			context,
			graph,
			std::move(callbacks),
			crg::Extent2D{ width, height },
			crg::ru::Config{ passCount });
		rgMainScenePurePass_ = runnable.get();
		return runnable;
	});
	mainScenePass.addInputTransfer(*shadowDone);
	crg::Attachment const* mainSceneColorAttach = nullptr;
	crg::Attachment const* mainSceneDepthAttach = nullptr;
	if (useSmaaPass) {
		mainSceneColorAttach = mainScenePass.addOutputColourTarget(
			rgSmaaSceneColorView,
			crg::ClearColorValue{ std::array<float, 4u>{ 0.886f, 0.886f, 0.886f, 1.0f } }
		);
		if (vks::tools::formatHasStencil(depthFormat)) {
			mainSceneDepthAttach = mainScenePass.addOutputDepthStencilTarget(
				rgSmaaSceneDepthView,
				crg::ClearDepthStencilValue{ 1.0f, 0u });
		} 
		else {
			mainSceneDepthAttach = mainScenePass.addOutputDepthTarget(
				rgSmaaSceneDepthView,
				crg::ClearDepthStencilValue{ 1.0f, 0u });
		}
	} 
	else {
		mainScenePass.addOutputColourTarget(
			rgSwapchainViews,
			crg::ClearColorValue{ std::array<float, 4u>{ 0.886f, 0.886f, 0.886f, 1.0f } }
		);
		if (vks::tools::formatHasStencil(depthFormat)) {
			mainScenePass.addOutputDepthStencilTarget(
				rgMainDepthView,
				crg::ClearDepthStencilValue{ 1.0f, 0u });
		} 
		else {
			mainScenePass.addOutputDepthTarget(
				rgMainDepthView,
				crg::ClearDepthStencilValue{ 1.0f, 0u });
		}
	}

	if (useSmaaPass) {
		if (!mainSceneColorAttach || !mainSceneDepthAttach || !rgSmaaEdgeView.data || !rgSmaaBlendView.data) return;
		auto& smaaEdgePass = rgGraph_->createPass("SmaaEdgePass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
		{
			auto callbacks = crg::RenderPass::Callbacks{
				[](uint32_t) {},
				[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t passIndex)
				{
					(void)rec;
					recordRenderGraphSmaaEdgePass(cmd, passIndex);
				},
				crg::RenderPass::GetSubpassContentsCallback([]() { return VK_SUBPASS_CONTENTS_INLINE; })
			};
			auto runnable = std::make_unique<crg::RenderPass>(
				pass,
				context,
				graph,
				std::move(callbacks),
				crg::Extent2D{ width, height },
				crg::ru::Config{ 1u });
			rgSmaaEdgePurePass_ = runnable.get();
			return runnable;
		});
		smaaEdgePass.addInputSampled(*mainSceneColorAttach, 0u);
		smaaEdgePass.addInputSampled(*mainSceneDepthAttach, 1u);
		auto* smaaEdgeAttach = smaaEdgePass.addOutputColourTarget(
			rgSmaaEdgeView,
			crg::ClearColorValue{ std::array<float, 4u>{ 0.0f, 0.0f, 0.0f, 0.0f } });

		auto& smaaBlendPass = rgGraph_->createPass("SmaaBlendPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
		{
			auto callbacks = crg::RenderPass::Callbacks{
				[](uint32_t) {},
				[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t passIndex)
				{
					(void)rec;
					recordRenderGraphSmaaBlendPass(cmd, passIndex);
				},
				crg::RenderPass::GetSubpassContentsCallback([]() { return VK_SUBPASS_CONTENTS_INLINE; })
			};
			auto runnable = std::make_unique<crg::RenderPass>(
				pass,
				context,
				graph,
				std::move(callbacks),
				crg::Extent2D{ width, height },
				crg::ru::Config{ 1u });
			rgSmaaBlendPurePass_ = runnable.get();
			return runnable;
		});
		if (!smaaEdgeAttach) return;
		smaaBlendPass.addInputSampled(*smaaEdgeAttach, 0u);
		auto* smaaBlendAttach = smaaBlendPass.addOutputColourTarget(
			rgSmaaBlendView,
			crg::ClearColorValue{ std::array<float, 4u>{ 0.0f, 0.0f, 0.0f, 0.0f } });

		auto& smaaResolvePass = rgGraph_->createPass("SmaaResolvePass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
		{
			auto callbacks = crg::RenderPass::Callbacks{
				[](uint32_t) {},
				[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t passIndex)
				{
					(void)rec;
					recordRenderGraphSmaaResolvePass(cmd, passIndex, currentBuffer);
				},
				crg::RenderPass::GetSubpassContentsCallback([]() { return VK_SUBPASS_CONTENTS_INLINE; }),
				crg::RenderPass::GetPassIndexCallback([this]() { return currentBuffer; })
			};
			const uint32_t passCount = std::max(1u, uint32_t(swapChain.images.size()));
			auto runnable = std::make_unique<crg::RenderPass>(
				pass,
				context,
				graph,
				std::move(callbacks),
				crg::Extent2D{ width, height },
				crg::ru::Config{ passCount });
			rgSmaaResolvePurePass_ = runnable.get();
			return runnable;
		});
		if (!smaaBlendAttach) return;
		smaaResolvePass.addInputSampled(*mainSceneColorAttach, 0u);
		smaaResolvePass.addInputSampled(*smaaBlendAttach, 1u);
		smaaResolvePass.addOutputColourTarget(
			rgSwapchainViews,
			crg::ClearColorValue{ std::array<float, 4u>{ 0.886f, 0.886f, 0.886f, 1.0f } });
	}

	for (const auto& swapView : rgSwapchainViews) {
		rgGraph_->addOutput(swapView, crg::makeLayoutState(crg::ImageLayout::ePresentSrc));
	}
#else
	// 过渡期：先将 Shadow/Opaque/Main 三段拆成独立 RG pass，
	// 非 RG 路径的 recordScenePasses 保持不变，逐步迁移。
	// --- RG Image/Views
	auto rgShadowTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGShadowToken",
		crg::ImageCreateFlags::eNone,
		crg::ImageType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ 1u, 1u, 1u },
		crg::ImageUsageFlags::eTransferSrc | crg::ImageUsageFlags::eTransferDst | crg::ImageUsageFlags::eColorAttachment,
		1u, 1u, crg::SampleCount::e1,
		crg::ImageTiling::eOptimal,
		crg::MemoryPropertyFlags::eDeviceLocal
	});
	auto rgShadowTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGShadowTokenView",
		rgShadowTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});
	auto rgOpaqueTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGOpaqueToken",
		crg::ImageCreateFlags::eNone,
		crg::ImageType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ 1u, 1u, 1u },
		crg::ImageUsageFlags::eTransferSrc | crg::ImageUsageFlags::eTransferDst | crg::ImageUsageFlags::eColorAttachment,
		1u, 1u, crg::SampleCount::e1,
		crg::ImageTiling::eOptimal,
		crg::MemoryPropertyFlags::eDeviceLocal
	});
	auto rgOpaqueTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGOpaqueTokenView",
		rgOpaqueTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});
	auto rgShadowGpuCullTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGShadowGpuCullToken",
		crg::ImageCreateFlags::eNone,
		crg::ImageType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ 1u, 1u, 1u },
		crg::ImageUsageFlags::eTransferSrc | crg::ImageUsageFlags::eTransferDst | crg::ImageUsageFlags::eColorAttachment,
		1u, 1u, crg::SampleCount::e1,
		crg::ImageTiling::eOptimal,
		crg::MemoryPropertyFlags::eDeviceLocal
	});
	auto rgShadowGpuCullTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGShadowGpuCullTokenView",
		rgShadowGpuCullTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});
	auto rgMainGpuCullTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGMainGpuCullToken",
		crg::ImageCreateFlags::eNone,
		crg::ImageType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ 1u, 1u, 1u },
		crg::ImageUsageFlags::eTransferSrc | crg::ImageUsageFlags::eTransferDst | crg::ImageUsageFlags::eColorAttachment,
		1u, 1u, crg::SampleCount::e1,
		crg::ImageTiling::eOptimal,
		crg::MemoryPropertyFlags::eDeviceLocal
	});
	auto rgMainGpuCullTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGMainGpuCullTokenView",
		rgMainGpuCullTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});
	auto rgMainSceneTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGMainSceneToken",
		crg::ImageCreateFlags::eNone,
		crg::ImageType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ 1u, 1u, 1u },
		crg::ImageUsageFlags::eTransferSrc | crg::ImageUsageFlags::eTransferDst | crg::ImageUsageFlags::eColorAttachment,
		1u, 1u, crg::SampleCount::e1,
		crg::ImageTiling::eOptimal,
		crg::MemoryPropertyFlags::eDeviceLocal
	});
	auto rgMainSceneTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGMainSceneTokenView",
		rgMainSceneTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});
	auto rgSmaaEdgeTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGSmaaEdgeToken",
		crg::ImageCreateFlags::eNone,
		crg::ImageType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ 1u, 1u, 1u },
		crg::ImageUsageFlags::eTransferSrc | crg::ImageUsageFlags::eTransferDst | crg::ImageUsageFlags::eColorAttachment,
		1u, 1u, crg::SampleCount::e1,
		crg::ImageTiling::eOptimal,
		crg::MemoryPropertyFlags::eDeviceLocal
	});
	auto rgSmaaEdgeTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGSmaaEdgeTokenView",
		rgSmaaEdgeTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});
	auto rgSmaaBlendTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGSmaaBlendToken",
		crg::ImageCreateFlags::eNone,
		crg::ImageType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ 1u, 1u, 1u },
		crg::ImageUsageFlags::eTransferSrc | crg::ImageUsageFlags::eTransferDst | crg::ImageUsageFlags::eColorAttachment,
		1u, 1u, crg::SampleCount::e1,
		crg::ImageTiling::eOptimal,
		crg::MemoryPropertyFlags::eDeviceLocal
	});
	auto rgSmaaBlendTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGSmaaBlendTokenView",
		rgSmaaBlendTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});
	crg::ImageViewId rgTransmissionView{};
	if (hasTransmission_)
	{
		if (!rgTransmissionFramebuffer_) createRgTransmissionFramebuffer();
		if (!rgTransmissionFramebuffer_) return;

		const uint32_t transmissionAttachmentIndex = isMSAAEnabled() ? 1u : 0u;
		const auto& transmissionAttachment = rgTransmissionFramebuffer_->attachments[transmissionAttachmentIndex];
		auto rgTransmissionImage = rgGraph_->createImage(crg::ImageData{
			"RGTransmissionExternal",
			crg::ImageCreateFlags::eNone,
			crg::ImageType::e2D,
			crg::convert(transmissionAttachment.format),
			{ rgTransmissionFramebuffer_->width, rgTransmissionFramebuffer_->height, 1u },
			crg::ImageUsageFlags::eColorAttachment | crg::ImageUsageFlags::eSampled,
			1u, 1u, crg::SampleCount::e1,
			crg::ImageTiling::eOptimal,
			crg::MemoryPropertyFlags::eDeviceLocal
		});
		rgResources_->importImage(rgTransmissionImage, transmissionAttachment.image);
		rgTransmissionView = rgGraph_->createView(crg::ImageViewData{
			"RGTransmissionExternalView",
			rgTransmissionImage,
			crg::ImageViewCreateFlags::eNone,
			crg::ImageViewType::e2D,
			crg::convert(transmissionAttachment.format),
			{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
		});
	}

	auto rgOutputImage = rgGraph_->createImage(crg::ImageData{
		"RGGraphOutput",
		crg::ImageCreateFlags::eNone,
		crg::ImageType::e2D,
		crg::convert(swapChain.colorFormat),
		{ width, height, 1u },
		crg::ImageUsageFlags::eColorAttachment,
		1u,
		1u,
		crg::SampleCount::e1,
		crg::ImageTiling::eOptimal,
		crg::MemoryPropertyFlags::eDeviceLocal
	});
	auto rgOutputView = rgGraph_->createView(crg::ImageViewData{
		"RGGraphOutputView",
		rgOutputImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::convert(swapChain.colorFormat),
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});

	// --- RG Pass
	auto& shadowGpuCullPass = rgGraph_->createPass("ShadowGpuCullPass", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
	{
		auto pipeCallbacks = []()->crg::PipelineState {
			return crg::getPipelineState(crg::PipelineStageFlags::eComputeShader);
		};

		crg::RunnablePass::Callbacks callbacks{
			[](uint32_t) {},
			crg::RunnablePass::GetPipelineStateCallback(pipeCallbacks),
			[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t)
			{
				(void)rec;
				recordRenderGraphShadowGpuCullPass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	auto* shadowGpuCullDone = shadowGpuCullPass.addOutputTransferImage(rgShadowGpuCullTokenView);

	auto& shadowPass = rgGraph_->createPass("ShadowPass", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
	{
		auto pipeCallbacks = []()->crg::PipelineState {
			return crg::getPipelineState(crg::PipelineStageFlags::eColorAttachmentOutput);
		};

		crg::RunnablePass::Callbacks callbacks{
			[](uint32_t) {},
			crg::RunnablePass::GetPipelineStateCallback(pipeCallbacks),
			[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t)
			{
				(void)rec;
				recordRenderGraphShadowPass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	shadowPass.addInputTransfer(*shadowGpuCullDone);
	auto* shadowDone = shadowPass.addOutputTransferImage(rgShadowTokenView);

	auto& mainGpuCullPass = rgGraph_->createPass("MainGpuCullPass", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
	{
		auto pipeCallbacks = []()->crg::PipelineState {
			return crg::getPipelineState(crg::PipelineStageFlags::eComputeShader);
		};

		crg::RunnablePass::Callbacks callbacks{
			[](uint32_t) {},
			crg::RunnablePass::GetPipelineStateCallback(pipeCallbacks),
			[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t)
			{
				(void)rec;
				recordRenderGraphMainGpuCullPass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	mainGpuCullPass.addInputTransfer(*shadowDone);
	auto* mainGpuCullDone = mainGpuCullPass.addOutputTransferImage(rgMainGpuCullTokenView);

	auto& opaquePass = rgGraph_->createPass("OpaquePass", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
	{
		auto pipeCallbacks = []()->crg::PipelineState {
			return crg::getPipelineState(crg::PipelineStageFlags::eColorAttachmentOutput);
		};

		crg::RunnablePass::Callbacks callbacks{
			[](uint32_t) {},
			crg::RunnablePass::GetPipelineStateCallback(pipeCallbacks),
			[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t)
			{
				(void)rec;
				recordRenderGraphOpaquePass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	opaquePass.addInputTransfer(*mainGpuCullDone);
	if (rgTransmissionView.data) opaquePass.addOutputColourTarget(rgTransmissionView);
	auto* opaqueDone = opaquePass.addOutputTransferImage(rgOpaqueTokenView);

	auto& mainScenePass = rgGraph_->createPass("MainScenePass", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
	{
		auto pipeCallbacks = []()->crg::PipelineState {
			return crg::getPipelineState(crg::PipelineStageFlags::eColorAttachmentOutput);
		};

		crg::RunnablePass::Callbacks callbacks{
			[](uint32_t) {},
			crg::RunnablePass::GetPipelineStateCallback(pipeCallbacks),
			[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t)
			{
				(void)rec;
				recordRenderGraphMainScenePass(cmd, currentBuffer);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	mainScenePass.addInputTransfer(*opaqueDone);
	if (rgTransmissionView.data) mainScenePass.addInputSampledImage(rgTransmissionView, 0u);
	auto* mainSceneDone = mainScenePass.addOutputTransferImage(rgMainSceneTokenView);

	auto& smaaEdgePass = rgGraph_->createPass("SmaaEdgePass", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
	{
		auto pipeCallbacks = []()->crg::PipelineState {
			return crg::getPipelineState(crg::PipelineStageFlags::eColorAttachmentOutput);
		};
		crg::RunnablePass::Callbacks callbacks{
			[](uint32_t) {},
			crg::RunnablePass::GetPipelineStateCallback(pipeCallbacks),
			[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t)
			{
				(void)rec;
				recordRenderGraphSmaaEdgePass(cmd, 0u);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	smaaEdgePass.addInputTransfer(*mainSceneDone);
	auto* smaaEdgeDone = smaaEdgePass.addOutputTransferImage(rgSmaaEdgeTokenView);

	auto& smaaBlendPass = rgGraph_->createPass("SmaaBlendPass", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
	{
		auto pipeCallbacks = []()->crg::PipelineState {
			return crg::getPipelineState(crg::PipelineStageFlags::eColorAttachmentOutput);
		};
		crg::RunnablePass::Callbacks callbacks{
			[](uint32_t) {},
			crg::RunnablePass::GetPipelineStateCallback(pipeCallbacks),
			[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t)
			{
				(void)rec;
				recordRenderGraphSmaaBlendPass(cmd, 0u);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	smaaBlendPass.addInputTransfer(*smaaEdgeDone);
	auto* smaaBlendDone = smaaBlendPass.addOutputTransferImage(rgSmaaBlendTokenView);

	auto& smaaResolvePass = rgGraph_->createPass("SmaaResolvePass", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
	{
		auto pipeCallbacks = []()->crg::PipelineState {
			return crg::getPipelineState(crg::PipelineStageFlags::eColorAttachmentOutput);
		};
		crg::RunnablePass::Callbacks callbacks{
			[](uint32_t) {},
			crg::RunnablePass::GetPipelineStateCallback(pipeCallbacks),
			[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t)
			{
				(void)rec;
				recordRenderGraphSmaaResolvePass(cmd, 0u, currentBuffer);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	smaaResolvePass.addInputTransfer(*smaaBlendDone);
	smaaResolvePass.addOutputColourTarget(rgOutputView);
	(void)smaaResolvePass;
#endif

	// --- Compile RG
	for (auto& runnable : rgRunnables_) {
		runnable.reset();
	}
	for (uint32_t i = 0; i < kMaxFramesInFlight; ++i) {
		rgRunnables_[i] = rgGraph_->compile(*rgContext_);
		if (rgRunnables_[i]) rgRunnables_[i]->record();
	}
	rgFrameSubmitted_.fill(false);
}

void VulkanGLTFSampleViewer::destroyRenderGraph()
{
	waitRenderGraphRunnablesIdle();
	if (sceneManager_) sceneManager_->collectAllRetiredModels();
	for (auto& runnable : rgRunnables_) runnable.reset();
	rgMainScenePurePass_ = nullptr;
	rgSmaaEdgePurePass_ = nullptr;
	rgSmaaBlendPurePass_ = nullptr;
	rgSmaaResolvePurePass_ = nullptr;
	rgMainScenePurePipelinePass_ = VK_NULL_HANDLE;
	rgPureUiPipelinePass_ = VK_NULL_HANDLE;
	rgFrameSubmitted_.fill(false);
	rgFrameIndex_ = 0;
	if (rgGraph_) rgGraph_.reset();
	if (rgContext_) rgContext_.reset();
	if (rgResources_) rgResources_.reset();
}

void VulkanGLTFSampleViewer::renderWithRenderGraph()
{
	TIMEPROFILE_FUNCTION_AUTO();
	createRenderGraphSyncObjects();
	const uint32_t frameIndex = rgFrameIndex_;
	// 复用飞行帧槽位前先等待其完成，再回收该槽位绑定的延迟销毁资源。
	if (rgFrameSubmitted_[frameIndex] && rgRunnables_[frameIndex]) {
		VK_CHECK_RESULT(rgRunnables_[frameIndex]->getFence().wait(UINT64_MAX));
		rgFrameSubmitted_[frameIndex] = false;
	}
	if (sceneManager_) sceneManager_->collectRetiredModels(frameIndex);

	VulkanExampleBase::prepareFrame();
	if (!isFrameAcquired()) return;

	if (!rgGraph_) initRenderGraph();
	auto& runnable = rgRunnables_[frameIndex];
	if (!runnable) return;
	assert(runnable);
	if (gpuDrivenEnabled_ && gpuDrivenResources_ && gpuDrivenResources_->isReady() && sceneManager_) {
		if (!gpuDrivenResources_->updatePerFrameResources(frameIndex, *sceneManager_, sceneModels_)) {
			gpuDrivenEnabled_ = false;
		}
	}

	crg::SemaphoreWait wait{ getFrameAcquireSemaphore(), crg::PipelineStageFlags::eColorAttachmentOutput };
	auto waits = runnable->run(wait, queue);
	VkSemaphore rgComplete = waits.empty() ? VK_NULL_HANDLE : waits[0].semaphore;
	if (rgComplete == VK_NULL_HANDLE) return;
	rgFrameSubmitted_[frameIndex] = true;
	rgFrameIndex_ = (frameIndex + 1u) % kMaxFramesInFlight;

	// In RG path, semaphores.renderComplete is currently unused.
	// Present directly waits on rgComplete returned by RunnableGraph::run().
	VkResult result = swapChain.queuePresent(queue, currentBuffer, rgComplete);
	if ((result == VK_ERROR_OUT_OF_DATE_KHR) || (result == VK_SUBOPTIMAL_KHR)) {
		windowResize();
		if (result == VK_ERROR_OUT_OF_DATE_KHR) return;
	}
	else {
		VK_CHECK_RESULT(result);
	}
}

#pragma endregion

