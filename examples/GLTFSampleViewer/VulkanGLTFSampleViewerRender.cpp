#include "VulkanGLTFSampleViewer.h"
#include "RenderGraph/FrameGraph.hpp"
#include "RenderGraph/FrameGraphFunctions.hpp"
#include "RenderGraph/GraphContext.hpp"
#include "RenderGraph/ResourceHandler.hpp"
#include "RenderGraph/RunnableGraph.hpp"
#include "RenderGraph/RunnablePass.hpp"

void VulkanGLTFSampleViewer::buildSceneDrawBatches(std::vector<SceneDrawBatch>& sceneBatches) const
{
	sceneBatches.clear();
	sceneBatches.reserve(sceneModels_.size());
	for (const auto& inst : sceneModels_) {
		if (!inst.model) continue;

		SceneDrawBatch batch;
		batch.model = inst.model.get();
		inst.model->getDrawableQueueGroup(batch.drawables, *userCamera_, inst.rootTransform);
		sceneBatches.push_back(batch);
	}
}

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
		enviroment_->descriptorSet,
		userCamera_->descriptorSet,
		lightMgr_->descriptorSet
	};
		
	auto func_bindVboIbo = [&](AnimatedModel& mdl) {
		VkDeviceSize offsets[1] = { 0 };
		vkCmdBindVertexBuffers(cmd, 0, 1, &mdl.vertices.buffer, offsets);
		vkCmdBindIndexBuffer(cmd, mdl.indices.buffer, 0, VK_INDEX_TYPE_UINT32);
	};

	const auto* mdl_pipe = pipelineMgr_->findModelPipeline(constantValue_, modelShaderMacros_);
	const auto linearConstant = constantValue_.withToneMap(TONEMAP_LINEAR);
	const auto* mdl_linear_pipe = pipelineMgr_->findModelPipeline(linearConstant, modelShaderMacros_);
	const auto* sky_pipe = pipelineMgr_->findSkyboxPipeline(constantValue_, skyboxShaderMacros_);
	const auto* sky_linear_pipe = pipelineMgr_->findSkyboxPipeline(linearConstant, skyboxShaderMacros_);
	SAFE_ASSERT(mdl_pipe && mdl_linear_pipe && sky_pipe && sky_linear_pipe);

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
			func_bindVboIbo(*batch.model);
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
				func_bindVboIbo(*skyBox_);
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

		func_beginPass(renderPass, width, height, frameBuffers[currentBuffer], "MainPass");
		{
			if (showEnviromentMap_) {
				func_bindPipeline(*sky_pipe);
				func_bindVboIbo(*skyBox_);
				for (auto& drawable : skyDQG.opaqueQueue_)
					func_draw(drawable, *sky_pipe);
			}

			func_drawModelQueues(*mdl_pipe, true, true, true);

			drawUI(cmd);
		}
		func_endPass();
	}
	else
	{
		func_beginPass(renderPass, width, height, frameBuffers[currentBuffer], "MainPass");
		{
			if (showEnviromentMap_) {
				func_bindPipeline(*sky_pipe);
				func_bindVboIbo(*skyBox_);
				for (auto& drawable : skyDQG.opaqueQueue_)
					func_draw(drawable, *sky_pipe);
			}

			func_drawModelQueues(*mdl_pipe, true, true, true);
			drawUI(cmd);
		}
		func_endPass();
	}
}

void VulkanGLTFSampleViewer::drawScene(int currentBuffer)
{
	VkCommandBufferBeginInfo cmdBufInfo = vks::initializers::commandBufferBeginInfo();
	VK_CHECK_RESULT(vkBeginCommandBuffer(drawCmdBuffers[currentBuffer], &cmdBufInfo));
	recordScenePasses(drawCmdBuffers[currentBuffer], currentBuffer);
	VK_CHECK_RESULT(vkEndCommandBuffer(drawCmdBuffers[currentBuffer]));
}
void VulkanGLTFSampleViewer::buildCommandBuffers()
{
	for (int i = 0; i < drawCmdBuffers.size(); ++i) {
		drawScene(i);
	}
}

void VulkanGLTFSampleViewer::prepare()
{
	initSettings();
	VulkanExampleBase::prepare();
	if (!initScene()) return;
	preparePipelines();
	buildCommandBuffers();
	prepared = true;
}
#pragma endregion

#pragma region render
void VulkanGLTFSampleViewer::updateScene()
{
	if (!paused) animationTime_ += timerSpeed * frameTimer;
	for (auto& inst : sceneModels_) {
		if (!inst.model) continue;
		inst.model->setAnimationTime(animationTime_);
	}

	userCamera_->uploadParams2Gpu();
	lightMgr_->uploadParams2Gpu();
	enviroment_->uploadParams2Gpu();
}
void VulkanGLTFSampleViewer::myRrenderFrame()
{
#if GLTF_USE_RENDERGRAPH
	if (!rgGraph_) initRenderGraph();
	if (!rgRunnable_) return;
	VK_CHECK_RESULT(rgRunnable_->getFence().wait(UINT64_MAX));

	updateOverlay();
	VulkanExampleBase::prepareFrame();

	updateScene();

	renderWithRenderGraph();
#else
	VulkanExampleBase::prepareFrame();
	VK_CHECK_RESULT(vkWaitForFences(device, 1, &waitFences[currentBuffer], VK_TRUE, UINT64_MAX));
	VK_CHECK_RESULT(vkResetFences(device, 1, &waitFences[currentBuffer]));
	updateOverlay();

	updateScene();

	drawScene(currentBuffer);
	submitInfo.commandBufferCount = 1;
	submitInfo.pCommandBuffers = &drawCmdBuffers[currentBuffer];
	VK_CHECK_RESULT(vkQueueSubmit(queue, 1, &submitInfo, waitFences[currentBuffer]));
	VulkanExampleBase::submitFrame();
#endif
}

void VulkanGLTFSampleViewer::render()
{
	if (!prepared)
		return;
	myRrenderFrame();
}
#pragma endregion

#pragma region renderGraph
void VulkanGLTFSampleViewer::initRenderGraph()
{
	if (rgGraph_) return;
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

	// GraphBuilder end-points come from pass attachments, not FrameGraph::addOutput.
	// Add one explicit output attachment so MainRenderPass is always part of the graph.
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

	auto& pass = rgGraph_->createPass("MainRenderPass", [this](crg::FramePass const& pass, crg::GraphContext& context, crg::RunnableGraph& graph)
	{
		auto pipeCallbacks = []()->crg::PipelineState { 
			return crg::getPipelineState(crg::PipelineStageFlags::eColorAttachmentOutput); 
		};

		crg::RunnablePass::Callbacks callbacks{
			[](uint32_t) {},
			crg::RunnablePass::GetPipelineStateCallback(pipeCallbacks),
			[this](crg::RecordContext& rec, VkCommandBuffer cmd, uint32_t)
			{
				recordRenderGraphScene(rec, cmd);
			}
		};
		return std::make_unique<crg::RunnablePass>(pass, context, graph, callbacks);
	});
	pass.addOutputColourTarget(rgOutputView);
	(void)pass;

	rgRunnable_ = rgGraph_->compile(*rgContext_);
	if (rgRunnable_) rgRunnable_->record();
}

void VulkanGLTFSampleViewer::destroyRenderGraph()
{
	if (rgRunnable_) rgRunnable_.reset();
	if (rgGraph_) rgGraph_.reset();
	if (rgContext_) rgContext_.reset();
	if (rgResources_) rgResources_.reset();
}

void VulkanGLTFSampleViewer::renderWithRenderGraph()
{
	assert(rgRunnable_);

	crg::SemaphoreWait wait{ semaphores.presentComplete, crg::PipelineStageFlags::eColorAttachmentOutput };
	auto waits = rgRunnable_->run(wait, queue);
	VkSemaphore rgComplete = waits.empty() ? VK_NULL_HANDLE : waits[0].semaphore;
	if (rgComplete == VK_NULL_HANDLE) return;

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

void VulkanGLTFSampleViewer::recordRenderGraphScene(crg::RecordContext& context, VkCommandBuffer cmd)
{
	(void)context;
	recordScenePasses(cmd, currentBuffer);
}
#pragma endregion

