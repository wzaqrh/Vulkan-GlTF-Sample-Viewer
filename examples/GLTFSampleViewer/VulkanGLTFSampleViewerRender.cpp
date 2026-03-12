#include "VulkanGLTFSampleViewer.h"
#include "StringHelper.h"
#include "TaskThreadPool.h"
#include "TimeProfile.h"
#include "VulkanCommandTaskManager.h"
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


const char* getGpuDrivenQueueLabel(GpuDrivenDrawQueue queue)
{
	switch (queue) {
	case GpuDrivenDrawQueue::Cutout:
		return "Cutout";
	case GpuDrivenDrawQueue::Transmission:
		return "Transmission";
	case GpuDrivenDrawQueue::Transparent:
		return "Transparent";
	case GpuDrivenDrawQueue::Opaque:
	default:
		return "Opaque";
	}
}

std::string buildPureQueueCaption(int passIndex, GpuDrivenDrawQueue queue)
{
	return vks::StringHelper::strFormat("RG%sPass.PureCRG.%d", getGpuDrivenQueueLabel(queue), passIndex);
}

std::string buildPureQueueDrawLabel(const std::string& caption, const std::string& modelName, GpuDrivenDrawQueue queue, size_t drawIndex)
{
	return vks::StringHelper::strFormat("%s.Draw.%s.%s.%zu", caption.c_str(), modelName.c_str(), getGpuDrivenQueueLabel(queue), drawIndex);
}

std::vector<SceneDrawRef> buildSortedSceneDrawRefs(std::vector<SceneDrawBatch>& sceneBatches, GpuDrivenDrawQueue queue)
{
	std::vector<SceneDrawRef> refs;
	for (size_t batchIndex = 0; batchIndex < sceneBatches.size(); ++batchIndex) {
		auto& batch = sceneBatches[batchIndex];
		std::vector<Drawable>* drawables = nullptr;
		switch (queue) {
		case GpuDrivenDrawQueue::Transmission:
			drawables = &batch.drawables.transmissionQueue_;
			break;
		case GpuDrivenDrawQueue::Transparent:
			drawables = &batch.drawables.transparentQueue_;
			break;
		default:
			break;
		}
		if (!drawables || !batch.model) continue;
		for (size_t drawIndex = 0; drawIndex < drawables->size(); ++drawIndex) {
			refs.push_back(SceneDrawRef{ batchIndex, drawIndex });
		}
	}
	std::stable_sort(refs.begin(), refs.end(), [&sceneBatches, queue](const SceneDrawRef& lhs, const SceneDrawRef& rhs) {
		const auto& lhsBatch = sceneBatches[lhs.batchIndex];
		const auto& rhsBatch = sceneBatches[rhs.batchIndex];
		const Drawable* lhsDrawable = nullptr;
		const Drawable* rhsDrawable = nullptr;
		switch (queue) {
		case GpuDrivenDrawQueue::Transmission:
			lhsDrawable = &lhsBatch.drawables.transmissionQueue_[lhs.drawIndex];
			rhsDrawable = &rhsBatch.drawables.transmissionQueue_[rhs.drawIndex];
			break;
		case GpuDrivenDrawQueue::Transparent:
			lhsDrawable = &lhsBatch.drawables.transparentQueue_[lhs.drawIndex];
			rhsDrawable = &rhsBatch.drawables.transparentQueue_[rhs.drawIndex];
			break;
		default:
			break;
		}
		if (!lhsDrawable || !rhsDrawable) return false;
		return lhsDrawable->depth_ > rhsDrawable->depth_;
	});
	return refs;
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

void insertComputeToIndirectBufferBarrier(VkCommandBuffer cmd, VkBuffer indirectBuffer, VkBuffer drawCountBuffer)
{
	if (indirectBuffer == VK_NULL_HANDLE || drawCountBuffer == VK_NULL_HANDLE) return;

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

void VulkanGLTFSampleViewer::buildSceneDrawBatches(std::vector<SceneDrawBatch>& sceneBatches)
{
	TIMEPROFILE_SCOPE_INTERVAL("Scene.BuildDrawBatches");
	sceneBatches.clear();
	sceneBatches.reserve(sceneModels_.size());
	if (!userCamera_ || sceneModels_.empty()) return;
	const glm::mat4 cameraViewProjection = userCamera_->getViewProjectionMatrix();

	const bool useParallelBuild =
		sceneDrawBatchThreadPool_ &&
		sceneDrawBatchThreadPool_->isEnabled() &&
		sceneModels_.size() >= 4;
	if (!useParallelBuild) 
	{
		for (auto& modelHandle : sceneModels_) {
			if (!modelHandle) continue;

			SceneDrawBatch batch;
			batch.model = modelHandle.get();
			modelHandle->getDrawableQueueGroupCulled(batch.drawables, *userCamera_, cameraViewProjection, modelHandle->rootTransform_);
			sceneBatches.push_back(std::move(batch));
		}
	}
	else 
	{
		std::vector<SceneDrawBatch> stagedBatches(sceneModels_.size());
		std::vector<uint8_t> validFlags(sceneModels_.size(), 0u);
		sceneDrawBatchThreadPool_->parallelFor(sceneModels_.size(), 2, [this, &stagedBatches, &validFlags, cameraViewProjection](size_t beginIndex, size_t endIndex) {
			for (size_t modelIndex = beginIndex; modelIndex < endIndex; ++modelIndex) {
				auto& modelHandle = sceneModels_[modelIndex];
				if (!modelHandle) continue;

				auto& batch = stagedBatches[modelIndex];
				batch.model = modelHandle.get();
				modelHandle->getDrawableQueueGroupCulled(batch.drawables, *userCamera_, cameraViewProjection, modelHandle->rootTransform_);
				validFlags[modelIndex] = 1u;
			}
			});
		for (size_t modelIndex = 0; modelIndex < stagedBatches.size(); ++modelIndex) {
			if (!validFlags[modelIndex]) continue;
			sceneBatches.push_back(std::move(stagedBatches[modelIndex]));
		}
	}
}

void VulkanGLTFSampleViewer::rebuildFrameSceneDrawCache()
{
	TIMEPROFILE_SCOPE_INTERVAL("Scene.RebuildDrawCache");
	buildSceneDrawBatches(frameSceneDrawBatches_);
	{
		TIMEPROFILE_SCOPE_INTERVAL("Scene.SortPerBatchQueues");
		for (auto& batch : frameSceneDrawBatches_) {
			batch.drawables.sortTransparentQueueByDepth();
			batch.drawables.sortTransmissionQueueByDepth();
		}
	}
	{
		TIMEPROFILE_SCOPE_INTERVAL("Scene.BuildTransmissionRefs");
		frameTransmissionDrawRefs_ = buildSortedSceneDrawRefs(frameSceneDrawBatches_, GpuDrivenDrawQueue::Transmission);
	}
	{
		TIMEPROFILE_SCOPE_INTERVAL("Scene.BuildTransparentRefs");
		frameTransparentDrawRefs_ = buildSortedSceneDrawRefs(frameSceneDrawBatches_, GpuDrivenDrawQueue::Transparent);
	}
	frameSkyDrawables_ = {};
	if (skyBox_ && userCamera_) {
		TIMEPROFILE_SCOPE_INTERVAL("Scene.BuildSkyDrawables");
		skyBox_->getDrawableQueueGroup(frameSkyDrawables_, *userCamera_);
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
	recordVsmBlurPass(cmd);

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
				for (auto& drawable : batch.drawables.cutoutQueue_)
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
	if (textureCommandTaskManager_) textureCommandTaskManager_->collectCompleted(false);
	tickEnvironmentBake();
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

	syncShadowMapDescriptorForCurrentMode();
	userCamera_->uploadParams2Gpu();
	lightMgr_->uploadParams2Gpu();
	enviroment_->uploadParams2Gpu();
	rebuildFrameSceneDrawCache();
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

void VulkanGLTFSampleViewer::recordRenderGraphShadowOpaquePass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.ShadowOpaquePass");
	recordShadowOpaqueCasterPass(cmd, frameSceneDrawBatches_);
}

void VulkanGLTFSampleViewer::recordRenderGraphShadowCutoutPass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.ShadowCutoutPass");
	recordShadowCutoutCasterPass(cmd, frameSceneDrawBatches_);
}

void VulkanGLTFSampleViewer::recordRenderGraphShadowPostPass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.ShadowPostPass");
	recordVsmBlurPass(cmd);
}

void VulkanGLTFSampleViewer::recordRenderGraphOpaquePass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.OpaquePass");
	if (!hasTransmission_ || !rgTransmissionFramebuffer_) return;

	defaultClearColor = { { 0.886f, 0.886f, 0.886f, 1.0f } };
	auto clearValues = buildMainPassClearValues(isMSAAEnabled(), defaultClearColor);

	auto& sceneBatches = frameSceneDrawBatches_;
	auto& skyDQG = frameSkyDrawables_;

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
		gpuDrivenResources_->hasDrawableInstances(frameIndex, GpuDrivenDrawQueue::Opaque);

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
				for (size_t drawIndex = 0; drawIndex < batch.drawables.cutoutQueue_.size(); ++drawIndex) {
					Drawable& drawable = batch.drawables.cutoutQueue_[drawIndex];
					const std::string label = vks::StringHelper::strFormat("RGOpaquePass.Draw.%s.CutoutCompat.%zu", modelName.c_str(), drawIndex);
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
			const uint32_t maxDrawCount = gpuDrivenResources_->getQueueInstanceCount(frameIndex, GpuDrivenDrawQueue::Opaque);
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

void VulkanGLTFSampleViewer::recordRenderGraphMainGpuCullPassForQueue(VkCommandBuffer cmd, GpuDrivenDrawQueue queue, const char* debugCaption)
{
	if (!gpuDrivenEnabled_ || !gpuDrivenResources_ || !gpuDrivenResources_->isReady()) return;

	const uint32_t frameIndex = rgFrameIndex_;
	const uint32_t instanceOffset = gpuDrivenResources_->getQueueInstanceOffset(frameIndex, queue);
	const uint32_t instanceCount = gpuDrivenResources_->getQueueInstanceCount(frameIndex, queue);
	if (instanceCount == 0) return;

	VkDescriptorSet computeDescriptorSet = gpuDrivenResources_->getMainComputeDescriptorSet(frameIndex);
	VkBuffer drawCountBuffer = gpuDrivenResources_->getMainDrawCountBuffer(frameIndex);
	if (!computeDescriptorSet || drawCountBuffer == VK_NULL_HANDLE) return;
	clearDrawCountBufferForCompute(cmd, drawCountBuffer);

	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, debugCaption ? debugCaption : "RGMainGpuCullPass");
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
	pushConstants.instanceStart = instanceOffset;
	pushConstants.instanceCount = instanceCount;
	pushConstants.maxDrawCount = instanceCount;
	pushConstants.preserveDrawOrder =
		(queue == GpuDrivenDrawQueue::Transparent || queue == GpuDrivenDrawQueue::Transmission) ? 1u : 0u;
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

	insertComputeToIndirectBufferBarrier(
		cmd,
		gpuDrivenResources_->getMainIndirectCmdBuffer(frameIndex),
		drawCountBuffer);

	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordRenderGraphMainGpuCullPass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.MainGpuCullPass");
	recordRenderGraphMainGpuCullPassForQueue(cmd, GpuDrivenDrawQueue::Opaque, "RGMainGpuCullPass");
}

void VulkanGLTFSampleViewer::recordRenderGraphCutoutGpuCullPass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.CutoutGpuCullPass");
	recordRenderGraphMainGpuCullPassForQueue(cmd, GpuDrivenDrawQueue::Cutout, "RGCutoutGpuCullPass");
}

void VulkanGLTFSampleViewer::recordRenderGraphTransmissionGpuCullPass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.TransmissionGpuCullPass");
	recordRenderGraphMainGpuCullPassForQueue(cmd, GpuDrivenDrawQueue::Transmission, "RGTransmissionGpuCullPass");
}

void VulkanGLTFSampleViewer::recordRenderGraphTransparentGpuCullPass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.TransparentGpuCullPass");
	recordRenderGraphMainGpuCullPassForQueue(cmd, GpuDrivenDrawQueue::Transparent, "RGTransparentGpuCullPass");
}

void VulkanGLTFSampleViewer::recordRenderGraphShadowOpaqueGpuCullPass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.ShadowOpaqueGpuCullPass");
	if (!gpuDrivenEnabled_ || !gpuDrivenResources_ || !gpuDrivenResources_->isReady()) return;

	const uint32_t frameIndex = rgFrameIndex_;
	const uint32_t instanceStart = gpuDrivenResources_->getShadowInstanceOffset(frameIndex, GpuDrivenDrawQueue::Opaque);
	const uint32_t instanceCount = gpuDrivenResources_->getShadowInstanceCount(frameIndex, GpuDrivenDrawQueue::Opaque);
	const uint32_t maxDrawCount = gpuDrivenResources_->getShadowMaxDrawCount(frameIndex, GpuDrivenDrawQueue::Opaque);
	if (maxDrawCount == 0) return;

	VkDescriptorSet computeDescriptorSet = gpuDrivenResources_->getShadowComputeDescriptorSet(frameIndex, GpuDrivenDrawQueue::Opaque);
	if (!computeDescriptorSet) return;
	clearDrawCountBufferForCompute(cmd, gpuDrivenResources_->getShadowDrawCountBuffer(frameIndex, GpuDrivenDrawQueue::Opaque));

	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "RGShadowOpaqueGpuCullPass");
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
	pushConstants.instanceStart = instanceStart;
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
	insertComputeToIndirectBufferBarrier(
		cmd,
		gpuDrivenResources_->getShadowIndirectCmdBuffer(frameIndex, GpuDrivenDrawQueue::Opaque),
		gpuDrivenResources_->getShadowDrawCountBuffer(frameIndex, GpuDrivenDrawQueue::Opaque));
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordRenderGraphShadowCutoutGpuCullPass(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.ShadowCutoutGpuCullPass");
	if (!gpuDrivenEnabled_ || !gpuDrivenResources_ || !gpuDrivenResources_->isReady()) return;

	const uint32_t frameIndex = rgFrameIndex_;
	const uint32_t instanceStart = gpuDrivenResources_->getShadowInstanceOffset(frameIndex, GpuDrivenDrawQueue::Cutout);
	const uint32_t instanceCount = gpuDrivenResources_->getShadowInstanceCount(frameIndex, GpuDrivenDrawQueue::Cutout);
	const uint32_t maxDrawCount = gpuDrivenResources_->getShadowMaxDrawCount(frameIndex, GpuDrivenDrawQueue::Cutout);
	if (maxDrawCount == 0) return;

	VkDescriptorSet computeDescriptorSet = gpuDrivenResources_->getShadowComputeDescriptorSet(frameIndex, GpuDrivenDrawQueue::Cutout);
	if (!computeDescriptorSet) return;
	clearDrawCountBufferForCompute(cmd, gpuDrivenResources_->getShadowDrawCountBuffer(frameIndex, GpuDrivenDrawQueue::Cutout));

	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, "RGShadowCutoutGpuCullPass");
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
	pushConstants.instanceStart = instanceStart;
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
	insertComputeToIndirectBufferBarrier(
		cmd,
		gpuDrivenResources_->getShadowIndirectCmdBuffer(frameIndex, GpuDrivenDrawQueue::Cutout),
		gpuDrivenResources_->getShadowDrawCountBuffer(frameIndex, GpuDrivenDrawQueue::Cutout));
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
	return ensurePureScenePipelinesForRenderPass(renderPass);
}

bool VulkanGLTFSampleViewer::ensurePureScenePipelinesForRenderPass(VkRenderPass renderPass)
{
	if (!pipelineMgr_ || !shaderMgr_ || !enviroment_ || !cameraFac_ || !lightMgr_ || !mtlFac_ || !model_) return false;
	if (renderPass == VK_NULL_HANDLE) return false;

	const auto linearConstant = constantValue_.withToneMap(TONEMAP_LINEAR);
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
	if (!pipelineMgr_->ensureModelPipeline(linearConstant, cfg.modelMacros)) return false;
	if (!pipelineMgr_->ensureSkyboxPipeline(constantValue_, cfg.skyboxMacros)) return false;
	if (!pipelineMgr_->ensureSkyboxPipeline(linearConstant, cfg.skyboxMacros)) return false;

	rgMainScenePurePipelinePass_ = renderPass;
	return true;
}

bool VulkanGLTFSampleViewer::ensurePureUiPipelineForRenderPass(VkRenderPass renderPass)
{
#if !GLTF_RG_USE_PURE_MAINSCENE_PASS
	(void)renderPass;
	return true;
#else
	if (renderPass == VK_NULL_HANDLE) return false;
	if (rgPureUiPipelinePass_ == renderPass && ui.pipeline != VK_NULL_HANDLE && ui.pipelineLayout != VK_NULL_HANDLE) return true;

	vkSafeDestroyPipeline(device, ui.pipeline);
	vkSafeDestroyPipelineLayout(device, ui.pipelineLayout);
	ui.preparePipeline(pipelineCache, renderPass, swapChain.colorFormat, depthFormat);
	rgPureUiPipelinePass_ = renderPass;
	return true;
#endif
}

bool VulkanGLTFSampleViewer::ensurePureUiPipeline(uint32_t resolvePassIndex)
{
#if !GLTF_RG_USE_PURE_MAINSCENE_PASS
	(void)resolvePassIndex;
	return true;
#else
	if (!rgSmaaResolvePurePass_) return false;
	const VkRenderPass renderPass = rgSmaaResolvePurePass_->getRenderPass(resolvePassIndex);
	return ensurePureUiPipelineForRenderPass(renderPass);
#endif
}

bool VulkanGLTFSampleViewer::syncShadowMapDescriptorForCurrentMode()
{
	if (!lightMgr_) return false;

	const bool useVsm = (constantValue_.shadowMode() == SHADOW_MODE_VSM);
	const VkImageView shadowView = useVsm ? shadowPass_.momentsArrayView : shadowPass_.depthArrayView;
	const VkSampler shadowSampler = shadowPass_.depthSampler;
	const VkImageLayout shadowLayout = useVsm
		? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
		: VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
	if (shadowView == VK_NULL_HANDLE || shadowSampler == VK_NULL_HANDLE) {
		shadowMapDescriptorView_ = VK_NULL_HANDLE;
		shadowMapDescriptorSampler_ = VK_NULL_HANDLE;
		shadowMapDescriptorLayout_ = VK_IMAGE_LAYOUT_UNDEFINED;
		return false;
	}
	if (shadowMapDescriptorView_ == shadowView && shadowMapDescriptorSampler_ == shadowSampler && shadowMapDescriptorLayout_ == shadowLayout) {
		return true;
	}

	lightMgr_->setShadowMap(shadowView, shadowSampler, shadowLayout);
	std::vector<VkWriteDescriptorSet> writeDescriptorSet;
	lightMgr_->uploadDescriptorSet2Gpu(writeDescriptorSet);
	if (!writeDescriptorSet.empty()) {
		vkUpdateDescriptorSets(device, static_cast<uint32_t>(writeDescriptorSet.size()), writeDescriptorSet.data(), 0, nullptr);
	}

	shadowMapDescriptorView_ = shadowView;
	shadowMapDescriptorSampler_ = shadowSampler;
	shadowMapDescriptorLayout_ = shadowLayout;
	return true;
}

void VulkanGLTFSampleViewer::recordRenderGraphMainScenePassPure(VkCommandBuffer cmd, int passIndex)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.MainScenePass.Pure");
	if (!ensurePureMainScenePipelines(uint32_t(passIndex))) return;
	if (!lightMgr_) return;
	const bool useSmaaPass = smaaEnabled_ && smaaPass_.isReady;
	auto& sceneBatches = frameSceneDrawBatches_;
	auto& skyDQG = frameSkyDrawables_;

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
	const VkPipeline primePipeline = wireframe_ ? mdlPipe->wireframe : mdlPipe->solid;
	if (primePipeline == VK_NULL_HANDLE) return;
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, primePipeline);
	const VkViewport viewport = vks::initializers::viewport((float)width, (float)height, 0.0f, 1.0f);
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	const VkRect2D scissor = vks::initializers::rect2D(width, height, 0, 0);
	vkCmdSetScissor(cmd, 0, 1, &scissor);

	const uint32_t frameIndex = rgFrameIndex_;
	const VkRenderPass pureRenderPass = rgMainScenePurePass_ ? rgMainScenePurePass_->getRenderPass(uint32_t(passIndex)) : VK_NULL_HANDLE;
	bool useGpuDrivenOpaque =
		gpuDrivenEnabled_ &&
		gpuDrivenResources_ &&
		gpuDrivenResources_->isReady() &&
		gpuDrivenResources_->hasDrawableInstances(frameIndex, GpuDrivenDrawQueue::Opaque);
	if (useGpuDrivenOpaque) {
		if (!pureRenderPass || !gpuDrivenResources_->ensureGraphicsPipelines(pureRenderPass)) {
			useGpuDrivenOpaque = false;
		}
	}

	auto func_bindPipeline = [&](const GLTFPipelineSet& mpipe) {
		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, wireframe_ ? mpipe.wireframe : mpipe.solid);
		vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mpipe.layout, ENVIROMENT_SET, descriptorSets.size(), descriptorSets.data(), 0, nullptr);
	};
	auto func_drawWithLabel = [&](Drawable& drawable, const GLTFPipelineSet& mpipe, const std::string& drawLabel) {
		if (debugLabel_) debugLabel_->beginCmdLabel(cmd, drawLabel);
		drawable.draw(cmd, mpipe.layout);
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
	};

	const bool foldTransparentIntoScenePass = useSmaaPass && !hasTransmission_;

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
		VkPipeline gdrPipeline = gpuDrivenResources_->getGraphicsPipeline(pureRenderPass, wireframe_, useSmaaPass);
		VkBuffer indirectBuffer = gpuDrivenResources_->getMainIndirectCmdBuffer(frameIndex);
		VkBuffer drawCountBuffer = gpuDrivenResources_->getMainDrawCountBuffer(frameIndex);
		const uint32_t maxDrawCount = gpuDrivenResources_->getQueueInstanceCount(frameIndex, GpuDrivenDrawQueue::Opaque);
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
			if (debugLabel_) debugLabel_->beginCmdLabel(cmd, vks::StringHelper::strFormat("%s.Draw.GpuDriven.%s.IndirectCount", caption.c_str(), getGpuDrivenQueueLabel(GpuDrivenDrawQueue::Opaque)));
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
	}

	if (foldTransparentIntoScenePass && !rgCutoutPurePass_) {
		for (size_t batchIndex = 0; batchIndex < sceneBatches.size(); ++batchIndex) {
			auto& batch = sceneBatches[batchIndex];
			if (!batch.model) continue;
			if (!func_bindVboIbo(*batch.model)) continue;
			const std::string modelName = batch.model->debugName_.empty()
				? ("Model." + std::to_string(batchIndex))
				: batch.model->debugName_;
			for (size_t drawIndex = 0; drawIndex < batch.drawables.transparentQueue_.size(); ++drawIndex) {
				Drawable& drawable = batch.drawables.transparentQueue_[drawIndex];
				const std::string label = vks::StringHelper::strFormat("%s.Draw.%s.TransparentFolded.%zu", caption.c_str(), modelName.c_str(), drawIndex);
				func_drawWithLabel(drawable, *mdlPipe, label);
			}
		}
	}

	if (!useSmaaPass && !rgCutoutPurePass_ && !rgTransmissionPurePass_ && !rgTransparentPurePass_) {
		drawUI(cmd);
	}
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordRenderGraphMainScenePassPureToSmaaSceneLegacy(VkCommandBuffer cmd)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.MainScenePass.Pure.LegacySmaaScene");
	if (!smaaEnabled_ || !smaaPass_.isReady || !smaaPass_.sceneFramebuffer) return;
	if (!lightMgr_) return;
	if (!ensurePureScenePipelinesForRenderPass(smaaPass_.sceneFramebuffer->renderPass)) return;

	defaultClearColor = { { 0.886f, 0.886f, 0.886f, 1.0f } };
	const auto clearValues = buildMainPassClearValues(false, defaultClearColor);

	auto& sceneBatches = frameSceneDrawBatches_;
	auto& skyDQG = frameSkyDrawables_;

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
	const auto* mdlPipe = pipelineMgr_->findModelPipeline(linearConstant, modelShaderMacros_);
	const auto* skyPipe = pipelineMgr_->findSkyboxPipeline(linearConstant, skyboxShaderMacros_);
	if (!mdlPipe || !skyPipe) return;

	auto func_bindPipeline = [&](const GLTFPipelineSet& mpipe) {
		vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, wireframe_ ? mpipe.wireframe : mpipe.solid);
		vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mpipe.layout, ENVIROMENT_SET, descriptorSets.size(), descriptorSets.data(), 0, nullptr);
	};
	auto func_drawWithLabel = [&](Drawable& drawable, const GLTFPipelineSet& mpipe, const std::string& drawLabel) {
		if (debugLabel_) debugLabel_->beginCmdLabel(cmd, drawLabel);
		drawable.draw(cmd, mpipe.layout);
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
	};

	const uint32_t frameIndex = rgFrameIndex_;
	bool useGpuDrivenOpaque =
		gpuDrivenEnabled_ &&
		gpuDrivenResources_ &&
		gpuDrivenResources_->isReady() &&
		gpuDrivenResources_->hasDrawableInstances(frameIndex, GpuDrivenDrawQueue::Opaque);
	if (useGpuDrivenOpaque) {
		if (!gpuDrivenResources_->ensureGraphicsPipelines(smaaPass_.sceneFramebuffer->renderPass)) {
			useGpuDrivenOpaque = false;
		}
	}

	const std::string caption = "RGMainPass.Pure.LegacySmaaScene";
	const VkViewport viewport = vks::initializers::viewport((float)width, (float)height, 0.0f, 1.0f);
	const VkRect2D scissor = vks::initializers::rect2D(width, height, 0, 0);
	VkRenderPassBeginInfo beginInfo = vks::initializers::renderPassBeginInfo();
	beginInfo.renderPass = smaaPass_.sceneFramebuffer->renderPass;
	beginInfo.framebuffer = smaaPass_.sceneFramebuffer->framebuffer;
	beginInfo.renderArea.offset = { 0, 0 };
	beginInfo.renderArea.extent = { width, height };
	beginInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
	beginInfo.pClearValues = clearValues.data();

	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, caption);
	vkCmdBeginRenderPass(cmd, &beginInfo, VK_SUBPASS_CONTENTS_INLINE);
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	vkCmdSetScissor(cmd, 0, 1, &scissor);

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
		VkPipeline gdrPipeline = gpuDrivenResources_->getGraphicsPipeline(smaaPass_.sceneFramebuffer->renderPass, wireframe_, true);
		VkBuffer indirectBuffer = gpuDrivenResources_->getMainIndirectCmdBuffer(frameIndex);
		VkBuffer drawCountBuffer = gpuDrivenResources_->getMainDrawCountBuffer(frameIndex);
		const uint32_t maxDrawCount = gpuDrivenResources_->getQueueInstanceCount(frameIndex, GpuDrivenDrawQueue::Opaque);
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
			if (debugLabel_) debugLabel_->beginCmdLabel(cmd, vks::StringHelper::strFormat("%s.Draw.GpuDriven.%s.IndirectCount", caption.c_str(), getGpuDrivenQueueLabel(GpuDrivenDrawQueue::Opaque)));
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
		const bool drawOpaqueInLegacy = (!useGpuDrivenOpaque) || batch.model->hasSkin();
		if (!drawOpaqueInLegacy) continue;

		const std::string modelName = batch.model->debugName_.empty()
			? ("Model." + std::to_string(batchIndex))
			: batch.model->debugName_;
		for (size_t drawIndex = 0; drawIndex < batch.drawables.opaqueQueue_.size(); ++drawIndex) {
			Drawable& drawable = batch.drawables.opaqueQueue_[drawIndex];
			const std::string label = vks::StringHelper::strFormat("%s.Draw.%s.Opaque.%zu", caption.c_str(), modelName.c_str(), drawIndex);
			func_drawWithLabel(drawable, *mdlPipe, label);
		}
	}

	vkCmdEndRenderPass(cmd);
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordRenderGraphCutoutPassPure(VkCommandBuffer cmd, int passIndex)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.CutoutPass.Pure");
	if (!rgCutoutPurePass_) return;
	const VkRenderPass pureRenderPass = rgCutoutPurePass_->getRenderPass(uint32_t(passIndex));
	if (!ensurePureScenePipelinesForRenderPass(pureRenderPass)) return;

	auto& sceneBatches = frameSceneDrawBatches_;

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
	const bool useSmaaPass = smaaEnabled_ && smaaPass_.isReady;
	const auto* mdlPipe = pipelineMgr_->findModelPipeline(useSmaaPass ? linearConstant : constantValue_, modelShaderMacros_);
	if (!mdlPipe) return;
	const VkPipeline activePipeline = wireframe_ ? mdlPipe->wireframe : (mdlPipe->cutout ? mdlPipe->cutout : mdlPipe->solid);
	if (activePipeline == VK_NULL_HANDLE) return;

	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, activePipeline);
	const VkViewport viewport = vks::initializers::viewport((float)width, (float)height, 0.0f, 1.0f);
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	const VkRect2D scissor = vks::initializers::rect2D(width, height, 0, 0);
	vkCmdSetScissor(cmd, 0, 1, &scissor);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mdlPipe->layout, ENVIROMENT_SET, descriptorSets.size(), descriptorSets.data(), 0, nullptr);

	const GpuDrivenDrawQueue queue = GpuDrivenDrawQueue::Cutout;
	const std::string caption = buildPureQueueCaption(passIndex, queue);
	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, caption);
	const uint32_t frameIndex = rgFrameIndex_;
	bool useGpuDrivenCutout =
		gpuDrivenEnabled_ &&
		gpuDrivenResources_ &&
		gpuDrivenResources_->isReady() &&
		gpuDrivenResources_->hasDrawableInstances(frameIndex, queue);
	if (useGpuDrivenCutout) {
		if (!pureRenderPass || !gpuDrivenResources_->getGraphicsPipeline(pureRenderPass, queue, wireframe_, useSmaaPass)) {
			useGpuDrivenCutout = false;
		}
	}

	if (useGpuDrivenCutout) {
		VkBuffer indirectBuffer = gpuDrivenResources_->getMainIndirectCmdBuffer(frameIndex);
		VkBuffer drawCountBuffer = gpuDrivenResources_->getMainDrawCountBuffer(frameIndex);
		VkDescriptorSet gdrDescriptorSet = gpuDrivenResources_->getGraphicsDescriptorSet(frameIndex);
		VkPipeline gdrPipeline = gpuDrivenResources_->getGraphicsPipeline(pureRenderPass, queue, wireframe_, useSmaaPass);
		const uint32_t maxDrawCount = gpuDrivenResources_->getQueueInstanceCount(frameIndex, queue);
		if (indirectBuffer && drawCountBuffer && gdrDescriptorSet && gdrPipeline && maxDrawCount > 0) {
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
			if (debugLabel_) debugLabel_->beginCmdLabel(cmd, vks::StringHelper::strFormat("%s.Draw.GpuDriven.%s.IndirectCount", caption.c_str(), getGpuDrivenQueueLabel(queue)));
			vkCmdDrawIndirectCount(
				cmd,
				indirectBuffer,
				0,
				drawCountBuffer,
				0,
				maxDrawCount,
				static_cast<uint32_t>(gpuDrivenResources_->getIndirectCmdStride()));
			if (debugLabel_) debugLabel_->endCmdLabel(cmd);

			vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, activePipeline);
			vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mdlPipe->layout, ENVIROMENT_SET, descriptorSets.size(), descriptorSets.data(), 0, nullptr);
		}
	}

	for (size_t batchIndex = 0; batchIndex < sceneBatches.size(); ++batchIndex) {
		auto& batch = sceneBatches[batchIndex];
		if (!batch.model) continue;
		if (!func_bindVboIbo(*batch.model)) continue;
		const std::string modelName = batch.model->debugName_.empty()
			? ("Model." + std::to_string(batchIndex))
			: batch.model->debugName_;
		if (useGpuDrivenCutout && !batch.model->hasSkin()) continue;
		for (size_t drawIndex = 0; drawIndex < batch.drawables.cutoutQueue_.size(); ++drawIndex) {
			Drawable& drawable = batch.drawables.cutoutQueue_[drawIndex];
			const std::string label = buildPureQueueDrawLabel(caption, modelName, queue, drawIndex);
			if (debugLabel_) debugLabel_->beginCmdLabel(cmd, label);
			drawable.draw(cmd, mdlPipe->layout);
			if (debugLabel_) debugLabel_->endCmdLabel(cmd);
		}
	}

	if (!useSmaaPass && !rgTransmissionPurePass_ && !rgTransparentPurePass_) {
		drawUI(cmd);
	}
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordRenderGraphTransmissionPassPure(VkCommandBuffer cmd, int passIndex)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.TransmissionPass.Pure");
	if (!rgTransmissionPurePass_) return;
	const VkRenderPass pureRenderPass = rgTransmissionPurePass_->getRenderPass(uint32_t(passIndex));
	if (!ensurePureScenePipelinesForRenderPass(pureRenderPass)) return;
	auto& sceneBatches = frameSceneDrawBatches_;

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
	const bool useSmaaPass = smaaEnabled_ && smaaPass_.isReady;
	const auto* mdlPipe = pipelineMgr_->findModelPipeline(useSmaaPass ? linearConstant : constantValue_, modelShaderMacros_);
	if (!mdlPipe) return;
	const VkPipeline activePipeline = wireframe_ ? mdlPipe->wireframe : (mdlPipe->transmission ? mdlPipe->transmission : mdlPipe->solid);
	if (activePipeline == VK_NULL_HANDLE) return;

	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, activePipeline);
	const VkViewport viewport = vks::initializers::viewport((float)width, (float)height, 0.0f, 1.0f);
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	const VkRect2D scissor = vks::initializers::rect2D(width, height, 0, 0);
	vkCmdSetScissor(cmd, 0, 1, &scissor);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mdlPipe->layout, ENVIROMENT_SET, descriptorSets.size(), descriptorSets.data(), 0, nullptr);

	const GpuDrivenDrawQueue queue = GpuDrivenDrawQueue::Transmission;
	const uint32_t frameIndex = rgFrameIndex_;
	bool useGpuDrivenTransmission =
		gpuDrivenEnabled_ &&
		gpuDrivenResources_ &&
		gpuDrivenResources_->isReady() &&
		gpuDrivenResources_->hasDrawableInstances(frameIndex, queue);
	if (useGpuDrivenTransmission) {
		if (!pureRenderPass || !gpuDrivenResources_->getGraphicsPipeline(pureRenderPass, queue, wireframe_, useSmaaPass)) {
			useGpuDrivenTransmission = false;
		}
	}
	const auto& sortedDrawables = frameTransmissionDrawRefs_;

	const std::string caption = buildPureQueueCaption(passIndex, queue);
	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, caption);
	if (useGpuDrivenTransmission) {
		VkBuffer indirectBuffer = gpuDrivenResources_->getMainIndirectCmdBuffer(frameIndex);
		VkBuffer drawCountBuffer = gpuDrivenResources_->getMainDrawCountBuffer(frameIndex);
		VkDescriptorSet gdrDescriptorSet = gpuDrivenResources_->getGraphicsDescriptorSet(frameIndex);
		VkPipeline gdrPipeline = gpuDrivenResources_->getGraphicsPipeline(pureRenderPass, queue, wireframe_, useSmaaPass);
		const uint32_t maxDrawCount = gpuDrivenResources_->getQueueInstanceCount(frameIndex, queue);
		if (indirectBuffer && drawCountBuffer && gdrDescriptorSet && gdrPipeline && maxDrawCount > 0) {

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
			if (debugLabel_) debugLabel_->beginCmdLabel(cmd, vks::StringHelper::strFormat("%s.Draw.GpuDriven.%s.IndirectCount", caption.c_str(), getGpuDrivenQueueLabel(queue)));
			vkCmdDrawIndirectCount(
				cmd,
				indirectBuffer,
				0,
				drawCountBuffer,
				0,
				maxDrawCount,
				static_cast<uint32_t>(gpuDrivenResources_->getIndirectCmdStride()));
			if (debugLabel_) debugLabel_->endCmdLabel(cmd);

			vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, activePipeline);
			vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mdlPipe->layout, ENVIROMENT_SET, descriptorSets.size(), descriptorSets.data(), 0, nullptr);
		}
	}

	AnimatedModel* boundModel = nullptr;
	for (size_t drawOrder = 0; drawOrder < sortedDrawables.size(); ++drawOrder) {
		const SceneDrawRef& drawRef = sortedDrawables[drawOrder];
		if (drawRef.batchIndex >= sceneBatches.size()) continue;
		auto& batch = sceneBatches[drawRef.batchIndex];
		if (!batch.model) continue;
		if (drawRef.drawIndex >= batch.drawables.transmissionQueue_.size()) continue;
		Drawable& drawable = batch.drawables.transmissionQueue_[drawRef.drawIndex];
		if (useGpuDrivenTransmission && !batch.model->hasSkin()) continue;
		if (batch.model != boundModel) {
			if (!func_bindVboIbo(*batch.model)) continue;
			boundModel = batch.model;
		}
		const std::string modelName = batch.model->debugName_.empty()
			? ("Model." + std::to_string(drawRef.batchIndex))
			: batch.model->debugName_;
		const std::string label = buildPureQueueDrawLabel(caption, modelName, queue, drawOrder);
		if (debugLabel_) debugLabel_->beginCmdLabel(cmd, label);
		drawable.draw(cmd, mdlPipe->layout);
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
	}
	if (!useSmaaPass && !rgTransparentPurePass_ && ensurePureUiPipelineForRenderPass(rgTransmissionPurePass_->getRenderPass(uint32_t(passIndex)))) {
		drawUI(cmd);
	}
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordRenderGraphTransparentPassPure(VkCommandBuffer cmd, int passIndex)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.TransparentPass.Pure");
	if (!rgTransparentPurePass_) return;
	const VkRenderPass pureRenderPass = rgTransparentPurePass_->getRenderPass(uint32_t(passIndex));
	if (!ensurePureScenePipelinesForRenderPass(pureRenderPass)) return;
	auto& sceneBatches = frameSceneDrawBatches_;
	const auto& sortedDrawables = frameTransparentDrawRefs_;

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
	const bool useSmaaPass = smaaEnabled_ && smaaPass_.isReady;
	const auto* mdlPipe = pipelineMgr_->findModelPipeline(useSmaaPass ? linearConstant : constantValue_, modelShaderMacros_);
	if (!mdlPipe) return;
	const VkPipeline activePipeline = wireframe_ ? mdlPipe->wireframe : (mdlPipe->transparent ? mdlPipe->transparent : mdlPipe->solid);
	if (activePipeline == VK_NULL_HANDLE) return;

	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, activePipeline);
	const VkViewport viewport = vks::initializers::viewport((float)width, (float)height, 0.0f, 1.0f);
	vkCmdSetViewport(cmd, 0, 1, &viewport);
	const VkRect2D scissor = vks::initializers::rect2D(width, height, 0, 0);
	vkCmdSetScissor(cmd, 0, 1, &scissor);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mdlPipe->layout, ENVIROMENT_SET, descriptorSets.size(), descriptorSets.data(), 0, nullptr);

	const GpuDrivenDrawQueue queue = GpuDrivenDrawQueue::Transparent;
	const uint32_t frameIndex = rgFrameIndex_;
	bool useGpuDrivenTransparent =
		gpuDrivenEnabled_ &&
		gpuDrivenResources_ &&
		gpuDrivenResources_->isReady() &&
		gpuDrivenResources_->hasDrawableInstances(frameIndex, queue);
	if (useGpuDrivenTransparent) {
		if (!pureRenderPass || !gpuDrivenResources_->getGraphicsPipeline(pureRenderPass, queue, wireframe_, useSmaaPass)) {
			useGpuDrivenTransparent = false;
		}
	}

	const std::string caption = buildPureQueueCaption(passIndex, queue);
	if (debugLabel_) debugLabel_->beginCmdLabel(cmd, caption);
	if (useGpuDrivenTransparent) {
		VkBuffer indirectBuffer = gpuDrivenResources_->getMainIndirectCmdBuffer(frameIndex);
		VkBuffer drawCountBuffer = gpuDrivenResources_->getMainDrawCountBuffer(frameIndex);
		VkDescriptorSet gdrDescriptorSet = gpuDrivenResources_->getGraphicsDescriptorSet(frameIndex);
		VkPipeline gdrPipeline = gpuDrivenResources_->getGraphicsPipeline(pureRenderPass, queue, wireframe_, useSmaaPass);
		const uint32_t maxDrawCount = gpuDrivenResources_->getQueueInstanceCount(frameIndex, queue);
		if (indirectBuffer && drawCountBuffer && gdrDescriptorSet && gdrPipeline && maxDrawCount > 0) {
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
			if (debugLabel_) debugLabel_->beginCmdLabel(cmd, vks::StringHelper::strFormat("%s.Draw.GpuDriven.%s.IndirectCount", caption.c_str(), getGpuDrivenQueueLabel(queue)));
			vkCmdDrawIndirectCount(
				cmd,
				indirectBuffer,
				0,
				drawCountBuffer,
				0,
				maxDrawCount,
				static_cast<uint32_t>(gpuDrivenResources_->getIndirectCmdStride()));
			if (debugLabel_) debugLabel_->endCmdLabel(cmd);

			vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, activePipeline);
			vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, mdlPipe->layout, ENVIROMENT_SET, descriptorSets.size(), descriptorSets.data(), 0, nullptr);
		}
	}

	AnimatedModel* boundModel = nullptr;
	for (size_t drawOrder = 0; drawOrder < sortedDrawables.size(); ++drawOrder) {
		const SceneDrawRef& drawRef = sortedDrawables[drawOrder];
		if (drawRef.batchIndex >= sceneBatches.size()) continue;
		auto& batch = sceneBatches[drawRef.batchIndex];
		if (!batch.model) continue;
		if (drawRef.drawIndex >= batch.drawables.transparentQueue_.size()) continue;
		Drawable& drawable = batch.drawables.transparentQueue_[drawRef.drawIndex];
		if (useGpuDrivenTransparent && !batch.model->hasSkin()) continue;
		if (batch.model != boundModel) {
			if (!func_bindVboIbo(*batch.model)) continue;
			boundModel = batch.model;
		}
		const std::string modelName = batch.model->debugName_.empty()
			? ("Model." + std::to_string(drawRef.batchIndex))
			: batch.model->debugName_;
		const std::string label = buildPureQueueDrawLabel(caption, modelName, queue, drawOrder);
		if (debugLabel_) debugLabel_->beginCmdLabel(cmd, label);
		drawable.draw(cmd, mdlPipe->layout);
		if (debugLabel_) debugLabel_->endCmdLabel(cmd);
	}
	if (!useSmaaPass && ensurePureUiPipelineForRenderPass(rgTransparentPurePass_->getRenderPass(uint32_t(passIndex)))) {
		drawUI(cmd);
	}
	if (debugLabel_) debugLabel_->endCmdLabel(cmd);
}

void VulkanGLTFSampleViewer::recordRenderGraphMainScenePass(VkCommandBuffer cmd, int currentBufferIn)
{
	TIMEPROFILE_SCOPE_INTERVAL("RG.MainScenePass");
	defaultClearColor = { { 0.886f, 0.886f, 0.886f, 1.0f } };
	auto clearValues = buildMainPassClearValues(isMSAAEnabled(), defaultClearColor);

	auto& sceneBatches = frameSceneDrawBatches_;
	auto& skyDQG = frameSkyDrawables_;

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
		gpuDrivenResources_->hasDrawableInstances(frameIndex, GpuDrivenDrawQueue::Opaque);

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
				const uint32_t maxDrawCount = gpuDrivenResources_->getQueueInstanceCount(frameIndex, GpuDrivenDrawQueue::Opaque);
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
					for (size_t drawIndex = 0; drawIndex < batch.drawables.cutoutQueue_.size(); ++drawIndex) {
						Drawable& drawable = batch.drawables.cutoutQueue_[drawIndex];
						const std::string label = vks::StringHelper::strFormat("%s.Draw.%s.CutoutCompat.%zu", caption.c_str(), modelName.c_str(), drawIndex);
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
	if (!ensurePureSmaaPipelines(passIndex)) return;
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
	if (!ensurePureSmaaPipelines(passIndex)) return;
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
	(void)currentBufferIn;
	if (!ensurePureSmaaPipelines(passIndex)) return;
	if (!ensurePureUiPipeline(passIndex)) return;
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
	rgCutoutPurePass_ = nullptr;
	rgTransmissionPurePass_ = nullptr;
	rgTransparentPurePass_ = nullptr;
	rgSmaaEdgePurePass_ = nullptr;
	rgSmaaBlendPurePass_ = nullptr;
	rgSmaaResolvePurePass_ = nullptr;
	rgMainScenePurePipelinePass_ = VK_NULL_HANDLE;
	rgPureUiPipelinePass_ = VK_NULL_HANDLE;
	rgUseLegacyMainSceneForSmaa_ = false;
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

	auto rgShadowCutoutGpuCullTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGShadowCutoutGpuCullToken.Pure",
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
	auto rgShadowCutoutGpuCullTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGShadowCutoutGpuCullTokenView.Pure",
		rgShadowCutoutGpuCullTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});

	auto rgShadowCutoutTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGShadowCutoutToken.Pure",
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
	auto rgShadowCutoutTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGShadowCutoutTokenView.Pure",
		rgShadowCutoutTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});

	auto rgShadowPostTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGShadowPostToken.Pure",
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
	auto rgShadowPostTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGShadowPostTokenView.Pure",
		rgShadowPostTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});

	auto rgMainGpuCullTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGMainGpuCullToken.Pure",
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
	auto rgMainGpuCullTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGMainGpuCullTokenView.Pure",
		rgMainGpuCullTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});

	auto rgCutoutGpuCullTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGCutoutGpuCullToken.Pure",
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
	auto rgCutoutGpuCullTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGCutoutGpuCullTokenView.Pure",
		rgCutoutGpuCullTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});

	auto rgTransmissionGpuCullTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGTransmissionGpuCullToken.Pure",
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
	auto rgTransmissionGpuCullTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGTransmissionGpuCullTokenView.Pure",
		rgTransmissionGpuCullTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});

	auto rgTransparentGpuCullTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGTransparentGpuCullToken.Pure",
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
	auto rgTransparentGpuCullTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGTransparentGpuCullTokenView.Pure",
		rgTransparentGpuCullTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});

	auto rgSceneSmaaTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGSceneSmaaToken.Pure",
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
	auto rgSceneSmaaTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGSceneSmaaTokenView.Pure",
		rgSceneSmaaTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});

	auto rgSmaaEdgeTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGSmaaEdgeToken.Pure",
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
	auto rgSmaaEdgeTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGSmaaEdgeTokenView.Pure",
		rgSmaaEdgeTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});

	auto rgSmaaBlendTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGSmaaBlendToken.Pure",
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
	auto rgSmaaBlendTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGSmaaBlendTokenView.Pure",
		rgSmaaBlendTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});

	auto& shadowOpaqueGpuCullPass = rgGraph_->createPass("ShadowOpaqueGpuCullPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
				recordRenderGraphShadowOpaqueGpuCullPass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	auto* shadowOpaqueGpuCullDone = shadowOpaqueGpuCullPass.addOutputTransferImage(rgShadowGpuCullTokenView);

	auto& shadowOpaquePass = rgGraph_->createPass("ShadowOpaquePass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
				recordRenderGraphShadowOpaquePass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	shadowOpaquePass.addInputTransfer(*shadowOpaqueGpuCullDone);
	auto* shadowOpaqueDone = shadowOpaquePass.addOutputTransferImage(rgShadowTokenView);

	auto& shadowCutoutGpuCullPass = rgGraph_->createPass("ShadowCutoutGpuCullPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
				recordRenderGraphShadowCutoutGpuCullPass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	shadowCutoutGpuCullPass.addInputTransfer(*shadowOpaqueDone);
	auto* shadowCutoutGpuCullDone = shadowCutoutGpuCullPass.addOutputTransferImage(rgShadowCutoutGpuCullTokenView);

	auto& shadowCutoutPass = rgGraph_->createPass("ShadowCutoutPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
				recordRenderGraphShadowCutoutPass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	shadowCutoutPass.addInputTransfer(*shadowCutoutGpuCullDone);
	auto* shadowCutoutDone = shadowCutoutPass.addOutputTransferImage(rgShadowCutoutTokenView);

	auto& shadowPostPass = rgGraph_->createPass("ShadowPostPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
				recordRenderGraphShadowPostPass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	shadowPostPass.addInputTransfer(*shadowCutoutDone);
	auto* shadowPostDone = shadowPostPass.addOutputTransferImage(rgShadowPostTokenView);

	auto& mainGpuCullPass = rgGraph_->createPass("MainGpuCullPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
	mainGpuCullPass.addInputTransfer(*shadowPostDone);
	auto* mainGpuCullDone = mainGpuCullPass.addOutputTransferImage(rgMainGpuCullTokenView);

	const bool useSmaaPass = smaaEnabled_ && smaaPass_.isReady && smaaPass_.sceneFramebuffer;

	bool sceneHasCutout = false;
	bool sceneHasTransparent = false;
	{
		std::vector<SceneDrawBatch> sceneBatches;
		buildSceneDrawBatches(sceneBatches);
		for (const auto& batch : sceneBatches) {
			if (!batch.drawables.cutoutQueue_.empty()) sceneHasCutout = true;
			if (!batch.drawables.transparentQueue_.empty()) sceneHasTransparent = true;
			if (sceneHasCutout && sceneHasTransparent) break;
		}
	}

	crg::ImageViewId rgSmaaSceneColorView{};
	crg::ImageViewId rgSmaaSceneDepthView{};
	crg::ImageViewId rgSmaaEdgeView{};
	crg::ImageViewId rgSmaaBlendView{};
	crg::ImageViewId rgTransmissionView{};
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

	if (hasTransmission_)
	{
		if (!rgTransmissionFramebuffer_) createRgTransmissionFramebuffer();
		if (!rgTransmissionFramebuffer_) return;

		const uint32_t transmissionAttachmentIndex = isMSAAEnabled() ? 1u : 0u;
		const auto& transmissionAttachment = rgTransmissionFramebuffer_->attachments[transmissionAttachmentIndex];
		auto rgTransmissionImage = rgGraph_->createImage(crg::ImageData{
			"RGTransmissionExternal.Pure",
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
			"RGTransmissionExternalView.Pure",
			rgTransmissionImage,
			crg::ImageViewCreateFlags::eNone,
			crg::ImageViewType::e2D,
			crg::convert(transmissionAttachment.format),
			{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
		});
	}

	auto* mainSceneInputDone = mainGpuCullDone;

	const bool foldTransparentIntoScenePass = useSmaaPass && !hasTransmission_;
	const bool useLegacyMainSceneForSmaa = useSmaaPass && !hasTransmission_ && !sceneHasCutout && !sceneHasTransparent;
	rgUseLegacyMainSceneForSmaa_ = useLegacyMainSceneForSmaa;
	auto& mainScenePass = rgGraph_->createPass("MainScenePass.Pure", [this, useLegacyMainSceneForSmaa](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph) -> std::unique_ptr<crg::RunnablePass>
	{
		const uint32_t passCount = std::max(1u, uint32_t(swapChain.images.size()));
		if (useLegacyMainSceneForSmaa) {
			auto pipeCallbacks = []()->crg::PipelineState {
				return crg::getPipelineState(crg::PipelineStageFlags::eColorAttachmentOutput);
			};
			crg::RunnablePass::Callbacks callbacks{
				[](uint32_t) {},
				crg::RunnablePass::GetPipelineStateCallback(pipeCallbacks),
				[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t)
				{
					(void)rec;
					recordRenderGraphMainScenePassPureToSmaaSceneLegacy(cmd);
				},
				crg::RunnablePass::GetPassIndexCallback([this]() { return currentBuffer; })
			};
			rgMainScenePurePass_ = nullptr;
			return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks, crg::ru::Config{ passCount });
		}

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
	mainScenePass.addInputTransfer(*mainSceneInputDone);
	crg::Attachment const* mainSceneColorAttach = nullptr;
	crg::Attachment const* mainSceneDepthAttach = nullptr;
	if (!useLegacyMainSceneForSmaa) {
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
			mainSceneColorAttach = mainScenePass.addOutputColourTarget(
				rgSwapchainViews,
				crg::ClearColorValue{ std::array<float, 4u>{ 0.886f, 0.886f, 0.886f, 1.0f } }
			);
			if (vks::tools::formatHasStencil(depthFormat)) {
				mainSceneDepthAttach = mainScenePass.addOutputDepthStencilTarget(
					rgMainDepthView,
					crg::ClearDepthStencilValue{ 1.0f, 0u });
			}
			else {
				mainSceneDepthAttach = mainScenePass.addOutputDepthTarget(
					rgMainDepthView,
					crg::ClearDepthStencilValue{ 1.0f, 0u });
			}
		}
	}

	crg::FramePass* lastScenePass = &mainScenePass;
	crg::Attachment const* finalSceneColorAttach = mainSceneColorAttach;
	crg::Attachment const* finalSceneDepthAttach = mainSceneDepthAttach;
	if (sceneHasCutout && finalSceneColorAttach && finalSceneDepthAttach) {
		auto& cutoutGpuCullPass = rgGraph_->createPass("CutoutGpuCullPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
					recordRenderGraphCutoutGpuCullPass(cmd);
				}
			};
			return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
		});
		cutoutGpuCullPass.addInputTransfer(*finalSceneColorAttach);
		auto* cutoutGpuCullDone = cutoutGpuCullPass.addOutputTransferImage(rgCutoutGpuCullTokenView);

		auto& cutoutPass = rgGraph_->createPass("CutoutPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
		{
			auto callbacks = crg::RenderPass::Callbacks{
				[](uint32_t) {},
				[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t passIndex)
				{
					(void)rec;
					recordRenderGraphCutoutPassPure(cmd, int(passIndex));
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
			rgCutoutPurePass_ = runnable.get();
			return runnable;
		});
		if (cutoutGpuCullDone) cutoutPass.addInputTransfer(*cutoutGpuCullDone);
		cutoutPass.addInputTransfer(*finalSceneColorAttach);
		finalSceneColorAttach = cutoutPass.addInOutColourTarget(*finalSceneColorAttach);
		if (vks::tools::formatHasStencil(depthFormat)) {
			finalSceneDepthAttach = cutoutPass.addInOutDepthStencilTarget(*finalSceneDepthAttach);
		}
		else {
			finalSceneDepthAttach = cutoutPass.addInOutDepthTarget(*finalSceneDepthAttach);
		}
		lastScenePass = &cutoutPass;
	}
	crg::Attachment const* transmissionSourceAttach = nullptr;
	if (hasTransmission_ && rgTransmissionView.data && finalSceneColorAttach) {
		auto& transmissionSourcePass = rgGraph_->createPass("TransmissionSourcePass.Pure", [this, useSmaaPass](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
		{
			auto pipeCallbacks = []()->crg::PipelineState {
				return crg::getPipelineState(crg::PipelineStageFlags::eTransfer);
			};
			crg::RunnablePass::Callbacks callbacks{
				[](uint32_t) {},
				crg::RunnablePass::GetPipelineStateCallback(pipeCallbacks),
				[this, useSmaaPass](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t passIndex)
				{
					(void)rec;
					if (!rgTransmissionFramebuffer_) return;

					const uint32_t transmissionAttachmentIndex = isMSAAEnabled() ? 1u : 0u;
					if (transmissionAttachmentIndex >= rgTransmissionFramebuffer_->attachments.size()) return;

					const VkImage dstImage = rgTransmissionFramebuffer_->attachments[transmissionAttachmentIndex].image;
					if (dstImage == VK_NULL_HANDLE) return;

					VkImage srcImage = VK_NULL_HANDLE;
					if (useSmaaPass) {
						if (!smaaPass_.sceneFramebuffer || smaaPass_.sceneFramebuffer->attachments.empty()) return;
						srcImage = smaaPass_.sceneFramebuffer->attachments[0].image;
					}
					else {
						if (passIndex >= swapChain.images.size()) return;
						srcImage = swapChain.images[passIndex];
					}
					if (srcImage == VK_NULL_HANDLE) return;

					VkImageCopy copyRegion{};
					copyRegion.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
					copyRegion.srcSubresource.layerCount = 1u;
					copyRegion.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
					copyRegion.dstSubresource.layerCount = 1u;
					copyRegion.extent = { width, height, 1u };

					vkCmdCopyImage(
						cmd,
						srcImage,
						VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
						dstImage,
						VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
						1u,
						&copyRegion);
				},
				crg::RunnablePass::GetPassIndexCallback([this]() { return currentBuffer; })
			};
			const uint32_t passCount = std::max(1u, uint32_t(swapChain.images.size()));
			return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks, crg::ru::Config{ passCount });
		});
		transmissionSourcePass.addInputTransfer(*finalSceneColorAttach);
		transmissionSourceAttach = transmissionSourcePass.addOutputTransferImage(rgTransmissionView);
	}

	if (hasTransmission_ && finalSceneColorAttach && finalSceneDepthAttach) {
		auto& transmissionGpuCullPass = rgGraph_->createPass("TransmissionGpuCullPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
					recordRenderGraphTransmissionGpuCullPass(cmd);
				}
			};
			return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
		});
		transmissionGpuCullPass.addInputTransfer(*finalSceneColorAttach);
		auto* transmissionGpuCullDone = transmissionGpuCullPass.addOutputTransferImage(rgTransmissionGpuCullTokenView);

		auto& transmissionPass = rgGraph_->createPass("TransmissionPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
		{
			auto callbacks = crg::RenderPass::Callbacks{
				[](uint32_t) {},
				[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t passIndex)
				{
					(void)rec;
					recordRenderGraphTransmissionPassPure(cmd, int(passIndex));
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
			rgTransmissionPurePass_ = runnable.get();
			return runnable;
		});
		if (transmissionSourceAttach) transmissionPass.addInputTransfer(*transmissionSourceAttach);
		if (transmissionGpuCullDone) transmissionPass.addInputTransfer(*transmissionGpuCullDone);
		if (rgTransmissionView.data) transmissionPass.addInputSampledImage(rgTransmissionView, 0u);
		finalSceneColorAttach = transmissionPass.addInOutColourTarget(*finalSceneColorAttach);
		if (vks::tools::formatHasStencil(depthFormat)) {
			finalSceneDepthAttach = transmissionPass.addInOutDepthStencilTarget(*finalSceneDepthAttach);
		}
		else {
			finalSceneDepthAttach = transmissionPass.addInOutDepthTarget(*finalSceneDepthAttach);
		}
		lastScenePass = &transmissionPass;
	}

	if (sceneHasTransparent && !foldTransparentIntoScenePass && finalSceneColorAttach && finalSceneDepthAttach) {
		auto& transparentGpuCullPass = rgGraph_->createPass("TransparentGpuCullPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
					recordRenderGraphTransparentGpuCullPass(cmd);
				}
			};
			return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
		});
		transparentGpuCullPass.addInputTransfer(*finalSceneColorAttach);
		auto* transparentGpuCullDone = transparentGpuCullPass.addOutputTransferImage(rgTransparentGpuCullTokenView);

		auto& transparentPass = rgGraph_->createPass("TransparentPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
		{
			auto callbacks = crg::RenderPass::Callbacks{
				[](uint32_t) {},
				[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t passIndex)
				{
					(void)rec;
					recordRenderGraphTransparentPassPure(cmd, int(passIndex));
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
			rgTransparentPurePass_ = runnable.get();
			return runnable;
		});
		if (transparentGpuCullDone) transparentPass.addInputTransfer(*transparentGpuCullDone);
		finalSceneColorAttach = transparentPass.addInOutColourTarget(*finalSceneColorAttach);
		if (vks::tools::formatHasStencil(depthFormat)) {
			finalSceneDepthAttach = transparentPass.addInOutDepthStencilTarget(*finalSceneDepthAttach);
		}
		else {
			finalSceneDepthAttach = transparentPass.addInOutDepthTarget(*finalSceneDepthAttach);
		}
		lastScenePass = &transparentPass;
	}

	if (useSmaaPass) {
		if (!lastScenePass) return;
		auto* sceneSmaaDone = lastScenePass->addOutputTransferImage(rgSceneSmaaTokenView);
		if (!sceneSmaaDone) return;

		auto& smaaEdgePass = rgGraph_->createPass("SmaaEdgePass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
					recordSmaaEdgePass(cmd, width, height);
				}
			};
			return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
		});
		smaaEdgePass.addInputTransfer(*sceneSmaaDone);
		auto* smaaEdgeDone = smaaEdgePass.addOutputTransferImage(rgSmaaEdgeTokenView);

		auto& smaaBlendPass = rgGraph_->createPass("SmaaBlendPass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
					recordSmaaBlendPass(cmd, width, height);
				}
			};
			return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
		});
		if (!smaaEdgeDone) return;
		smaaBlendPass.addInputTransfer(*smaaEdgeDone);
		auto* smaaBlendDone = smaaBlendPass.addOutputTransferImage(rgSmaaBlendTokenView);

		auto& smaaResolvePass = rgGraph_->createPass("SmaaResolvePass.Pure", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
					recordSmaaResolvePass(cmd, frameBuffers[currentBuffer], width, height, true);
				}
			};
			return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
		});
		if (!smaaBlendDone) return;
		smaaResolvePass.addInputTransfer(*smaaBlendDone);
	}
	else {
		for (const auto& swapView : rgSwapchainViews) {
			rgGraph_->addOutput(swapView, crg::makeLayoutState(crg::ImageLayout::ePresentSrc));
		}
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

	auto rgShadowCutoutGpuCullTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGShadowCutoutGpuCullToken",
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
	auto rgShadowCutoutGpuCullTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGShadowCutoutGpuCullTokenView",
		rgShadowCutoutGpuCullTokenImage,
		crg::ImageViewCreateFlags::eNone,
		crg::ImageViewType::e2D,
		crg::PixelFormat::eR8_UNORM,
		{ crg::ImageAspectFlags::eColor, 0u, 1u, 0u, 1u }
	});

	auto rgShadowCutoutTokenImage = rgGraph_->createImage(crg::ImageData{
		"RGShadowCutoutToken",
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
	auto rgShadowCutoutTokenView = rgGraph_->createView(crg::ImageViewData{
		"RGShadowCutoutTokenView",
		rgShadowCutoutTokenImage,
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
	auto& shadowOpaqueGpuCullPass = rgGraph_->createPass("ShadowOpaqueGpuCullPass", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
				recordRenderGraphShadowOpaqueGpuCullPass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	auto* shadowOpaqueGpuCullDone = shadowOpaqueGpuCullPass.addOutputTransferImage(rgShadowGpuCullTokenView);

	auto& shadowOpaquePass = rgGraph_->createPass("ShadowOpaquePass", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
				recordRenderGraphShadowOpaquePass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	shadowOpaquePass.addInputTransfer(*shadowOpaqueGpuCullDone);
	auto* shadowOpaqueDone = shadowOpaquePass.addOutputTransferImage(rgShadowTokenView);

	auto& shadowCutoutGpuCullPass = rgGraph_->createPass("ShadowCutoutGpuCullPass", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
				recordRenderGraphShadowCutoutGpuCullPass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	shadowCutoutGpuCullPass.addInputTransfer(*shadowOpaqueDone);
	auto* shadowCutoutGpuCullDone = shadowCutoutGpuCullPass.addOutputTransferImage(rgShadowCutoutGpuCullTokenView);

	auto& shadowCutoutPass = rgGraph_->createPass("ShadowCutoutPass", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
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
				recordRenderGraphShadowCutoutPass(cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	shadowCutoutPass.addInputTransfer(*shadowCutoutGpuCullDone);
	auto* shadowCutoutDone = shadowCutoutPass.addOutputTransferImage(rgShadowCutoutTokenView);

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
	mainGpuCullPass.addInputTransfer(*shadowCutoutDone);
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
	if (pipelineMgr_) {
		const uint32_t passCount = std::max(1u, uint32_t(swapChain.images.size()));
		auto purgePassPipelines = [this, passCount](auto* pass) {
			if (!pass) return;
			for (uint32_t passIndex = 0; passIndex < passCount; ++passIndex) {
				pipelineMgr_->purgePipelinesForRenderPass(pass->getRenderPass(passIndex));
			}
		};
		purgePassPipelines(rgMainScenePurePass_);
		purgePassPipelines(rgCutoutPurePass_);
		purgePassPipelines(rgTransmissionPurePass_);
		purgePassPipelines(rgTransparentPurePass_);
	}
	for (auto& runnable : rgRunnables_) runnable.reset();
	rgMainScenePurePass_ = nullptr;
	rgCutoutPurePass_ = nullptr;
	rgTransmissionPurePass_ = nullptr;
	rgTransparentPurePass_ = nullptr;
	rgSmaaEdgePurePass_ = nullptr;
	rgSmaaBlendPurePass_ = nullptr;
	rgSmaaResolvePurePass_ = nullptr;
	rgMainScenePurePipelinePass_ = VK_NULL_HANDLE;
	rgPureUiPipelinePass_ = VK_NULL_HANDLE;
	rgUseLegacyMainSceneForSmaa_ = false;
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
	if (gpuDrivenEnabled_ && gpuDrivenResources_ && gpuDrivenResources_->isReady() && sceneManager_ && sceneManager_->consumeGdrStaticDirty()) {
		gpuDrivenResources_->rebuildStaticResources(*sceneManager_, sceneModels_);
		applyDebugLabelsToSceneResources();
	}
	if (gpuDrivenEnabled_ && gpuDrivenResources_ && gpuDrivenResources_->isReady() && sceneManager_) {
		const glm::mat4 viewMatrix = userCamera_ ? userCamera_->getViewMatrix() : glm::mat4(1.0f);
		if (!gpuDrivenResources_->updatePerFrameResources(frameIndex, *sceneManager_, sceneModels_, viewMatrix)) {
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

