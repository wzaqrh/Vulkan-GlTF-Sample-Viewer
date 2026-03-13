#include "VulkanGLTFSampleViewer.h"
#include "RenderGraph/FrameGraph.hpp"
#include "RenderGraph/GraphContext.hpp"
#include "RenderGraph/ResourceHandler.hpp"
#include "RenderGraph/RunnableGraph.hpp"
#include "ModelLoadProgress.h"
#include "TaskThreadPool.h"
#include "TinyGltfTool.h"
#include "TimeProfile.h"
#include "VulkanCommandTaskManager.h"
#include <filesystem>
#include <algorithm>
#if defined(_WIN32)
#include <windows.h>
#endif

#pragma region Lifecycle
VulkanGLTFSampleViewer::VulkanGLTFSampleViewer() 
{
	title = "homework1";
	camera.type = Camera::CameraType::lookat;
	camera.flipY = true;
	camera.setPosition(glm::vec3(0.0f, 0.0f, -1.0f));
	camera.setRotation(glm::vec3(0.0f, 45.0f, 0.0f));
	camera.setPerspective(45, (float)width / (float)height, 0.1f, 256.0f);
	camera.movementSpeed = 0.1;
	camera.rotationSpeed = 0.1;
	timerSpeed = 1.0;

	settings.validation = true;

	modelShaderName_ = {
		"gltf.vert",
		"gltf2.frag"
	};
	skyboxShaderName_ = {
		"sky.vert",
		"sky.frag"
	};

	pipelineMgr_ = std::make_unique<GLTFPipelineManager>();
	shaderMgr_ = std::make_unique<GLTFShaderManager>();
	debugLabel_ = std::make_unique<GLTFDebugLabelHelper>();
	sceneResourceFactory_ = std::make_unique<SceneResourceFactory>();
	sceneManager_ = std::make_unique<SceneManager>();
	sceneDrawBatchThreadPool_ = std::make_unique<gltfviewer::TaskThreadPool>(gltfviewer::computeDefaultTaskThreadCount());
	gpuDrivenResources_ = std::make_unique<GpuDrivenResources>();

	modelFilleName_ = "ToyCar";
	enviromentName_ = "neutral";
	loadSettingsFromIni();
	applyStartupArgsFromCommandLine();
}
void MultiSampleTarget::destroy(VkDevice device)
{
	vkSafeDestroyImage(device, this->color.image, nullptr);
	vkSafeDestroyImageView(device, this->color.view, nullptr);
	vkSafeFreeMemory(device, this->color.memory, nullptr);
	
	vkSafeDestroyImage(device, this->depth.image, nullptr);
	vkSafeDestroyImageView(device, this->depth.view, nullptr);
	vkSafeFreeMemory(device, this->depth.memory, nullptr);
}
VulkanGLTFSampleViewer::~VulkanGLTFSampleViewer()
{
	destroyRenderGraph();
	destroyRenderGraphSyncObjects();
	if (gpuDrivenResources_) gpuDrivenResources_->destroy(device, descriptorPool);
	if (pipelineMgr_) pipelineMgr_->destroy();
	if (shaderMgr_) shaderMgr_->destroy();
	shadowPass_.destroy(device, descriptorPool);
	smaaPass_.destroy(device, descriptorPool);
	
	multisampleTarget_.destroy(this->device);
	if (rgTransmissionFramebuffer_) rgTransmissionFramebuffer_->destroy();
#if !GLTF_USE_RENDERGRAPH
	if (opaqueFramebuffer_) opaqueFramebuffer_->destroy();
#endif
	if (sceneManager_) sceneManager_->clear();
	sceneModels_.clear();
	model_.reset();
	skyBox_.reset();

	if (enviroment_) enviroment_->destroy();
	if (lightMgr_) lightMgr_->destroy();
	if (cameraFac_) cameraFac_->destroy();
	if (mtlFac_) mtlFac_->destroy();
	if (userCamera_) userCamera_->destroy();
}
#pragma endregion

#pragma region InitAndDeviceFeatures
void VulkanGLTFSampleViewer::getEnabledFeatures()
{
	// Fill mode non solid is required for wireframe display
	if (deviceFeatures.fillModeNonSolid) enabledFeatures.fillModeNonSolid = VK_TRUE;

	gpuDrivenSupported_ = false;
	gpuVulkan12Features_ = { VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
	deviceCreatepNextChain = nullptr;

	VkPhysicalDeviceVulkan12Features vulkan12Support{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };
	VkPhysicalDeviceFeatures2 features2{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2 };
	features2.pNext = &vulkan12Support;
	vkGetPhysicalDeviceFeatures2(physicalDevice, &features2);

	const bool hasRequiredDescriptorIndexing =
		vulkan12Support.descriptorIndexing &&
		vulkan12Support.runtimeDescriptorArray &&
		vulkan12Support.descriptorBindingPartiallyBound &&
		vulkan12Support.descriptorBindingVariableDescriptorCount &&
		vulkan12Support.shaderSampledImageArrayNonUniformIndexing;
	const bool hasBda = (vulkan12Support.bufferDeviceAddress == VK_TRUE);
	const bool hasDrawIndirectCount = (vulkan12Support.drawIndirectCount == VK_TRUE);
	if (hasBda && hasRequiredDescriptorIndexing && hasDrawIndirectCount)
	{
		gpuVulkan12Features_.descriptorIndexing = VK_TRUE;
		gpuVulkan12Features_.bufferDeviceAddress = VK_TRUE;
		gpuVulkan12Features_.runtimeDescriptorArray = VK_TRUE;
		gpuVulkan12Features_.descriptorBindingPartiallyBound = VK_TRUE;
		gpuVulkan12Features_.descriptorBindingVariableDescriptorCount = VK_TRUE;
		gpuVulkan12Features_.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
		gpuVulkan12Features_.drawIndirectCount = VK_TRUE;

		deviceCreatepNextChain = &gpuVulkan12Features_;
		gpuDrivenSupported_ = true;
	}
	if (deviceFeatures.shaderInt64) enabledFeatures.shaderInt64 = VK_TRUE;
}
std::string VulkanGLTFSampleViewer::getSampleShadersPath() const
{
	return VulkanExampleBase::getShadersPath() + "GLTFSampleViewer/";
}

static VkSampleCountFlagBits getMaxUsableSampleCount(VkPhysicalDevice physicalDevice, VkSampleCountFlagBits preferSample = VK_SAMPLE_COUNT_16_BIT)
{
	VkPhysicalDeviceProperties physicalDeviceProperties;
	vkGetPhysicalDeviceProperties(physicalDevice, &physicalDeviceProperties);
	VkSampleCountFlags supportedSampleCount = physicalDeviceProperties.limits.framebufferColorSampleCounts &
											  physicalDeviceProperties.limits.framebufferDepthSampleCounts;
	std::vector<VkSampleCountFlagBits> possibleSampleCounts{
		VK_SAMPLE_COUNT_64_BIT, VK_SAMPLE_COUNT_32_BIT, VK_SAMPLE_COUNT_16_BIT, VK_SAMPLE_COUNT_8_BIT, VK_SAMPLE_COUNT_4_BIT, VK_SAMPLE_COUNT_2_BIT
	};
	for (VkSampleCountFlagBits possibleSampleCount : possibleSampleCounts) {
		if (possibleSampleCount <= preferSample && (supportedSampleCount & possibleSampleCount)) {
			return possibleSampleCount;
		}
	}
	return VK_SAMPLE_COUNT_1_BIT;
}
void VulkanGLTFSampleViewer::initSettings()
{
	//sampleCount_ = getMaxUsableSampleCount(physicalDevice);
	sampleCount_ = VK_SAMPLE_COUNT_1_BIT;
	ui.rasterizationSamples = sampleCount_;
}
#pragma endregion

#pragma region RenderSetup
void VulkanGLTFSampleViewer::setupRenderPass()
{
	attachmentSize_ = { width, height };

	std::vector<VkAttachmentDescription> attachments;
	if (isMSAAEnabled())
	{
		attachments.resize(3, VkAttachmentDescription{});

		// Multisampled attachment that we render to
		auto& attachment_0 = attachments[0];
		attachment_0.format = swapChain.colorFormat;
		attachment_0.samples = sampleCount_;
		attachment_0.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		attachment_0.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		attachment_0.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		attachment_0.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		attachment_0.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		attachment_0.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

		// This is the frame buffer attachment to where the multisampled image
		// will be resolved to and which will be presented to the swapchain
		auto& attachment_1 = attachments[1];
		attachment_1.format = swapChain.colorFormat;
		attachment_1.samples = VK_SAMPLE_COUNT_1_BIT;
		attachment_1.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		attachment_1.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		attachment_1.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		attachment_1.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		attachment_1.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		attachment_1.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

		// Multisampled depth attachment we render to
		auto& attachment_2 = attachments[2];
		attachment_2.format = depthFormat;
		attachment_2.samples = sampleCount_;
		attachment_2.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		attachment_2.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		attachment_2.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		attachment_2.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		attachment_2.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		attachment_2.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
	}
	else
	{
		attachments.resize(2, VkAttachmentDescription{});

		auto& attachment_0 = attachments[0];
		attachment_0.format = swapChain.colorFormat;
		attachment_0.samples = VK_SAMPLE_COUNT_1_BIT;
		attachment_0.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		attachment_0.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		attachment_0.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		attachment_0.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		attachment_0.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		attachment_0.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

		// Depth attachment
		auto& attachment_1 = attachments[1];
		attachment_1.format = depthFormat;
		attachment_1.samples = VK_SAMPLE_COUNT_1_BIT;
		attachment_1.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		attachment_1.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		attachment_1.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		attachment_1.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		attachment_1.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		attachment_1.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
	}

	VkSubpassDescription subpass = {};
	VkAttachmentReference colorReference = {};
	VkAttachmentReference resolveReference = {};
	VkAttachmentReference depthReference = {};
	if (isMSAAEnabled())
	{
		colorReference.attachment = 0;
		colorReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

		resolveReference.attachment = 1;
		resolveReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

		depthReference.attachment = 2;
		depthReference.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

		subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		subpass.colorAttachmentCount = 1;
		subpass.pColorAttachments = &colorReference;
		subpass.pResolveAttachments = &resolveReference;
		subpass.pDepthStencilAttachment = &depthReference;
	}
	else
	{
		colorReference.attachment = 0;
		colorReference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

		depthReference.attachment = 1;
		depthReference.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

		subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		subpass.colorAttachmentCount = 1;
		subpass.pColorAttachments = &colorReference;
		subpass.pDepthStencilAttachment = &depthReference;
	}

	std::array<VkSubpassDependency, 2> dependencies{};
	{
		// Depth attachment
		auto& dependencies_0 = dependencies[0];
		dependencies_0.srcSubpass = VK_SUBPASS_EXTERNAL;
		dependencies_0.dstSubpass = 0;
		dependencies_0.srcStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dependencies_0.dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dependencies_0.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		dependencies_0.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
		dependencies_0.dependencyFlags = 0;

		// Color attachment
		auto& dependencies_1 = dependencies[1];
		dependencies_1.srcSubpass = VK_SUBPASS_EXTERNAL;
		dependencies_1.dstSubpass = 0;
		dependencies_1.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependencies_1.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependencies_1.srcAccessMask = 0;
		dependencies_1.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;
		dependencies_1.dependencyFlags = 0;
	}

	VkRenderPassCreateInfo renderPassInfo = vks::initializers::renderPassCreateInfo();
	renderPassInfo.attachmentCount = attachments.size();
	renderPassInfo.pAttachments = attachments.data();
	renderPassInfo.subpassCount = 1;
	renderPassInfo.pSubpasses = &subpass;
	renderPassInfo.dependencyCount = dependencies.size();
	renderPassInfo.pDependencies = dependencies.data();
	if (mainPass_.renderPass) vkDestroyRenderPass(device, mainPass_.renderPass, nullptr);
	mainPass_.renderPass = VK_NULL_HANDLE;
	uiRenderPass = VK_NULL_HANDLE;
	VK_CHECK_RESULT(vkCreateRenderPass(device, &renderPassInfo, nullptr, &mainPass_.renderPass));
	// UI 管线沿用主通道 RenderPass，避免引入额外 UI 独立通道。
	uiRenderPass = mainPass_.renderPass;
	if (debugLabel_) {
		debugLabel_->setDevice(device);
		debugLabel_->setRenderPass(mainPass_.renderPass, "MainScene.RenderPass");
	}
}
void VulkanGLTFSampleViewer::setupMultisampleTarget()
{
	// Check if device supports requested sample count for color and depth frame buffer
	assert((deviceProperties.limits.framebufferColorSampleCounts & sampleCount_) && (deviceProperties.limits.framebufferDepthSampleCounts & sampleCount_));

	// Color target
	VkImageCreateInfo info = vks::initializers::imageCreateInfo();
	info.imageType = VK_IMAGE_TYPE_2D;
	info.format = swapChain.colorFormat;
	info.extent.width = width;
	info.extent.height = height;
	info.extent.depth = 1;
	info.mipLevels = 1;
	info.arrayLayers = 1;
	info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	info.tiling = VK_IMAGE_TILING_OPTIMAL;
	info.samples = sampleCount_;
	// Image will only be used as a transient target
	info.usage = VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	VK_CHECK_RESULT(vkCreateImage(device, &info, nullptr, &multisampleTarget_.color.image));

	VkMemoryRequirements memReqs;
	vkGetImageMemoryRequirements(device, multisampleTarget_.color.image, &memReqs);
	VkMemoryAllocateInfo memAlloc = vks::initializers::memoryAllocateInfo();
	memAlloc.allocationSize = memReqs.size;
	// We prefer a lazily allocated memory type
	// This means that the memory gets allocated when the implementation sees fit, e.g. when first using the images
	VkBool32 lazyMemTypePresent;
	memAlloc.memoryTypeIndex = vulkanDevice->getMemoryType(memReqs.memoryTypeBits, VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT, &lazyMemTypePresent);
	if (!lazyMemTypePresent)
	{
		// If this is not available, fall back to device local memory
		memAlloc.memoryTypeIndex = vulkanDevice->getMemoryType(memReqs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	}
	VK_CHECK_RESULT(vkAllocateMemory(device, &memAlloc, nullptr, &multisampleTarget_.color.memory));
	vkBindImageMemory(device, multisampleTarget_.color.image, multisampleTarget_.color.memory, 0);

	// Create image view for the MSAA target
	VkImageViewCreateInfo viewInfo = vks::initializers::imageViewCreateInfo();
	viewInfo.image = multisampleTarget_.color.image;
	viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
	viewInfo.format = swapChain.colorFormat;
	viewInfo.components.r = VK_COMPONENT_SWIZZLE_R;
	viewInfo.components.g = VK_COMPONENT_SWIZZLE_G;
	viewInfo.components.b = VK_COMPONENT_SWIZZLE_B;
	viewInfo.components.a = VK_COMPONENT_SWIZZLE_A;
	viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	viewInfo.subresourceRange.levelCount = 1;
	viewInfo.subresourceRange.layerCount = 1;
	VK_CHECK_RESULT(vkCreateImageView(device, &viewInfo, nullptr, &multisampleTarget_.color.view));
	if (debugLabel_) {
		debugLabel_->setImage(multisampleTarget_.color.image, "MainScene.MSAA.Color.Image");
		debugLabel_->setImageView(multisampleTarget_.color.view, "MainScene.MSAA.Color.View");
	}

	// Depth target
	info.imageType = VK_IMAGE_TYPE_2D;
	info.format = depthFormat;
	info.extent.width = width;
	info.extent.height = height;
	info.extent.depth = 1;
	info.mipLevels = 1;
	info.arrayLayers = 1;
	info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	info.tiling = VK_IMAGE_TILING_OPTIMAL;
	info.samples = sampleCount_;
	// Image will only be used as a transient target
	info.usage = VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
	info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	VK_CHECK_RESULT(vkCreateImage(device, &info, nullptr, &multisampleTarget_.depth.image));

	vkGetImageMemoryRequirements(device, multisampleTarget_.depth.image, &memReqs);
	memAlloc = vks::initializers::memoryAllocateInfo();
	memAlloc.allocationSize = memReqs.size;
	memAlloc.memoryTypeIndex = vulkanDevice->getMemoryType(memReqs.memoryTypeBits, VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT, &lazyMemTypePresent);
	if (!lazyMemTypePresent) memAlloc.memoryTypeIndex = vulkanDevice->getMemoryType(memReqs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	VK_CHECK_RESULT(vkAllocateMemory(device, &memAlloc, nullptr, &multisampleTarget_.depth.memory));
	vkBindImageMemory(device, multisampleTarget_.depth.image, multisampleTarget_.depth.memory, 0);

	// Create image view for the MSAA target
	viewInfo.image = multisampleTarget_.depth.image;
	viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
	viewInfo.format = depthFormat;
	viewInfo.components.r = VK_COMPONENT_SWIZZLE_R;
	viewInfo.components.g = VK_COMPONENT_SWIZZLE_G;
	viewInfo.components.b = VK_COMPONENT_SWIZZLE_B;
	viewInfo.components.a = VK_COMPONENT_SWIZZLE_A;
	viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
	if (depthFormat >= VK_FORMAT_D16_UNORM_S8_UINT) viewInfo.subresourceRange.aspectMask |= VK_IMAGE_ASPECT_STENCIL_BIT;
	viewInfo.subresourceRange.levelCount = 1;
	viewInfo.subresourceRange.layerCount = 1;
	VK_CHECK_RESULT(vkCreateImageView(device, &viewInfo, nullptr, &multisampleTarget_.depth.view));
	if (debugLabel_) {
		debugLabel_->setImage(multisampleTarget_.depth.image, "MainScene.MSAA.Depth.Image");
		debugLabel_->setImageView(multisampleTarget_.depth.view, "MainScene.MSAA.Depth.View");
	}
}
void VulkanGLTFSampleViewer::setupFrameBuffer()
{
	// SRS - If the window is resized, the MSAA attachments need to be released and recreated
	if (attachmentSize_.width != width || attachmentSize_.height != height)
	{
		attachmentSize_ = { width, height };
		multisampleTarget_.destroy(this->device);
	}

	setupMultisampleTarget();

	VkFramebufferCreateInfo frameBufferCreateInfo = {};
	frameBufferCreateInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
	frameBufferCreateInfo.pNext = NULL;
	frameBufferCreateInfo.renderPass = mainPass_.renderPass;
	frameBufferCreateInfo.width = width;
	frameBufferCreateInfo.height = height;
	frameBufferCreateInfo.layers = 1;
	// Create frame buffers for every swap chain image
	frameBuffers.resize(swapChain.images.size());
	for (uint32_t i = 0; i < frameBuffers.size(); i++) 
	{
		std::vector<VkImageView> attachments;
		if (isMSAAEnabled())
		{
			attachments.resize(3);
			attachments[0] = multisampleTarget_.color.view;
			attachments[1] = swapChain.imageViews[i];
			attachments[2] = multisampleTarget_.depth.view;
		}
		else
		{
			attachments.resize(2);
			attachments[0] = swapChain.imageViews[i];
			attachments[1] = multisampleTarget_.depth.view;
		}
		frameBufferCreateInfo.attachmentCount = attachments.size();
		frameBufferCreateInfo.pAttachments = attachments.data();	
		VK_CHECK_RESULT(vkCreateFramebuffer(device, &frameBufferCreateInfo, nullptr, &frameBuffers[i]));
		if (debugLabel_) {
			debugLabel_->setImage(swapChain.images[i], "Swapchain.Image." + std::to_string(i));
			debugLabel_->setImageView(swapChain.imageViews[i], "Swapchain.ImageView." + std::to_string(i));
			debugLabel_->setFramebuffer(frameBuffers[i], "MainScene.SwapchainFB." + std::to_string(i));
		}
	}
}

void VulkanGLTFSampleViewer::buildCommandBuffers()
{
	// 目前仅维护 RG 渲染路径，命令录制由 RenderGraph 内部管理。
}

void VulkanGLTFSampleViewer::prepare()
{
	initSettings();
	VulkanExampleBase::prepare();
	textureCommandTaskManager_ = std::make_unique<vks::CommandTaskManager>(vulkanDevice, vulkanDevice->commandPool);
	if (!initScene()) return;
	preparePipelines();
	syncAllFlightFrameResources();
	buildCommandBuffers();
	prepared = true;
}
#pragma endregion

#pragma region SceneLoadHelpers
static std::string NormalizeDirForJoin(std::string path)
{
	if (path.empty()) return path;
	const char back = path.back();
	if (back != '/' && back != '\\') path.push_back('/');
	return path;
}

static EnviromentImagesPath MakeEnvImgsPath(std::string envCubeRootDir, std::string envName, std::string lutRootDir)
{
	envCubeRootDir = NormalizeDirForJoin(std::move(envCubeRootDir));
	lutRootDir = NormalizeDirForJoin(std::move(lutRootDir));
	if (lutRootDir.empty()) lutRootDir = envCubeRootDir;

	EnviromentImagesPath eip;
	eip.lambertEnvPath = envCubeRootDir + envName + "/lambertian/diffuse.ktx2";

	eip.ggxEnvPath = envCubeRootDir + envName + "/ggx/specular.ktx2";
	eip.ggxLutPath = lutRootDir + "lut_ggx.png";

	eip.charlieEnvPath = envCubeRootDir + envName + "/charlie/sheen.ktx2";
	eip.charlieLutPath = lutRootDir + "lut_charlie.png";

	eip.sheenLutPath = lutRootDir + "lut_sheen_E.png";
	return eip;
};

static bool isEnviromentImagesPathValid(const EnviromentImagesPath& imagesPath)
{
	return std::filesystem::exists(imagesPath.lambertEnvPath)
		&& std::filesystem::exists(imagesPath.ggxEnvPath)
		&& std::filesystem::exists(imagesPath.charlieEnvPath)
		&& std::filesystem::exists(imagesPath.ggxLutPath)
		&& std::filesystem::exists(imagesPath.charlieLutPath)
		&& std::filesystem::exists(imagesPath.sheenLutPath);
}

static EnvTransmissionSource GetTransmissionSource(
	const std::shared_ptr<vks::Framebuffer>& framebuffer,
	bool isMSAAEnabled)
{
	EnvTransmissionSource source{};
	if (!framebuffer) return source;
	const uint32_t transmissionIndex = isMSAAEnabled ? 1u : 0u;
	if (transmissionIndex >= framebuffer->attachments.size()) return source;
	const auto& attachment = framebuffer->attachments[transmissionIndex];
	source.image = attachment.image;
	source.format = attachment.format;
	source.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	return source;
}

static bool LoadGltfModelFromFile(tinygltf::Model& gltfMdl, const std::string& filename, std::function<void(float)> progress = nullptr)
{
	TIMEPROFILE_FUNCTION();
	const bool result = TinyGltfTool::loadModelFromFile(gltfMdl, filename, true, std::move(progress));
	if (!result) {
		MessageBox(NULL, ("load model file " + filename + " failed!").c_str(), "LoadGltfModelFromFile error", MB_OK);
	}
	return result;
}
static std::string ResolveModelFilePath(const std::string& modelNameOrPath, bool modelGlb, const std::string& modelAssetPath)
{
	if (!vks::tools::getFileNameExtension(modelNameOrPath).empty()) return modelNameOrPath;
	std::filesystem::path path = std::filesystem::path(modelAssetPath) / "Models" / modelNameOrPath;
	if (modelGlb) {
		path /= "glTF-Binary";
		path /= modelNameOrPath + ".glb";
	}
	else {
		path /= "glTF";
		path /= modelNameOrPath + ".gltf";
	}
	return path.generic_string();
}
static std::string BuildModelDebugName(const std::string& modelNameOrPath)
{
	if (vks::tools::getFileNameExtension(modelNameOrPath).empty()) return modelNameOrPath;
	return std::filesystem::path(modelNameOrPath).stem().string();
}
static bool LoadModelByNameOrPath(
	tinygltf::Model& model,
	const std::string& modelNameOrPath,
	bool modelGlb,
	const std::string& modelAssetPath,
	std::string* resolvedPath = nullptr,
	std::function<void(float)> progress = nullptr)
{
	const std::string path = ResolveModelFilePath(modelNameOrPath, modelGlb, modelAssetPath);
	if (resolvedPath) *resolvedPath = path;
	return LoadGltfModelFromFile(model, path, std::move(progress));
}
#pragma endregion

void VulkanGLTFSampleViewer::refreshEnvironmentAssetList()
{
	enviromentSources_.clear();
	enviromentDisplayNames_.clear();

	const std::string builtinRoot = getEnviromentAssetPath();
	const std::filesystem::path builtinRootPath = std::filesystem::path(builtinRoot);
	const std::string lutRoot = builtinRoot;
	if (std::filesystem::exists(builtinRootPath)) {
		for (const auto& entry : std::filesystem::directory_iterator(builtinRootPath)) {
			if (!entry.is_directory()) continue;

			EnviromentSourceEntry sourceEntry{};
			sourceEntry.selectionName = entry.path().filename().string();
			sourceEntry.cubeRootDir = builtinRoot;
			sourceEntry.envName = sourceEntry.selectionName;
			sourceEntry.lutRootDir = lutRoot;
			sourceEntry.isCache = false;

			const EnviromentImagesPath imagesPath = MakeEnvImgsPath(sourceEntry.cubeRootDir, sourceEntry.envName, sourceEntry.lutRootDir);
			if (!isEnviromentImagesPathValid(imagesPath)) continue;
			enviromentSources_.push_back(std::move(sourceEntry));
		}
	}

	const std::filesystem::path cacheRootPath = std::filesystem::current_path() / "cache" / "ibl";
	if (std::filesystem::exists(cacheRootPath)) {
		const std::string cacheRoot = cacheRootPath.generic_string();
		for (const auto& entry : std::filesystem::directory_iterator(cacheRootPath)) {
			if (!entry.is_directory()) continue;
			const std::string cacheDirName = entry.path().filename().string();

			EnviromentSourceEntry sourceEntry{};
			sourceEntry.selectionName = "cache/" + cacheDirName;
			sourceEntry.cubeRootDir = cacheRoot;
			sourceEntry.envName = cacheDirName;
			sourceEntry.lutRootDir = lutRoot;
			sourceEntry.isCache = true;

			const EnviromentImagesPath imagesPath = MakeEnvImgsPath(sourceEntry.cubeRootDir, sourceEntry.envName, sourceEntry.lutRootDir);
			if (!isEnviromentImagesPathValid(imagesPath)) continue;
			enviromentSources_.push_back(std::move(sourceEntry));
		}
	}

	std::stable_sort(enviromentSources_.begin(), enviromentSources_.end(), [](const EnviromentSourceEntry& lhs, const EnviromentSourceEntry& rhs) {
		if (lhs.selectionName == "neutral" && rhs.selectionName != "neutral") return true;
		if (rhs.selectionName == "neutral" && lhs.selectionName != "neutral") return false;
		if (lhs.isCache != rhs.isCache) return !lhs.isCache;
		return lhs.selectionName < rhs.selectionName;
	});

	enviromentDisplayNames_.reserve(enviromentSources_.size());
	for (const EnviromentSourceEntry& sourceEntry : enviromentSources_) {
		enviromentDisplayNames_.push_back(sourceEntry.selectionName);
	}

	if (enviromentDisplayNames_.empty()) return;
	const bool hasCurrentSelection = std::find(enviromentDisplayNames_.begin(), enviromentDisplayNames_.end(), enviromentName_) != enviromentDisplayNames_.end();
	if (hasCurrentSelection) return;
	const auto neutralIt = std::find(enviromentDisplayNames_.begin(), enviromentDisplayNames_.end(), "neutral");
	if (neutralIt != enviromentDisplayNames_.end()) {
		enviromentName_ = *neutralIt;
		return;
	}
	enviromentName_ = enviromentDisplayNames_.front();
}

bool VulkanGLTFSampleViewer::resolveEnviromentImagesPath(const std::string& envSelection, EnviromentImagesPath& outPath) const
{
	for (const EnviromentSourceEntry& sourceEntry : enviromentSources_) {
		if (sourceEntry.selectionName != envSelection) continue;
		EnviromentImagesPath resolvedPath = MakeEnvImgsPath(sourceEntry.cubeRootDir, sourceEntry.envName, sourceEntry.lutRootDir);
		if (!isEnviromentImagesPathValid(resolvedPath)) return false;
		outPath = std::move(resolvedPath);
		return true;
	}
	return false;
}

bool VulkanGLTFSampleViewer::startEnvironmentBake(const std::string& panoramaPath, bool applyWhenDone)
{
	if (panoramaPath.empty()) {
		envIblStatus_ = "Environment bake failed: empty panorama path";
		return false;
	}

	envIblPanoramaPath_ = panoramaPath;
	envIblApplyWhenDone_ = applyWhenDone;
	if (!envIblBaker_.start(envIblPanoramaPath_, envIblBakeConfig_)) {
		const auto& failed = envIblBaker_.getLastResult();
		if (!failed.errorText.empty()) envIblStatus_ = failed.errorText;
		else envIblStatus_ = "Environment bake start failed";
		return false;
	}

	const EnvironmentIblBakeState state = envIblBaker_.getState();
	if (state == EnvironmentIblBakeState::CacheHit) {
		const auto& result = envIblBaker_.getLastResult();
		envIblStatus_ = result.statusText.empty() ? "Environment bake cache hit" : result.statusText;
	}
	else {
		envIblStatus_ = envIblBaker_.getStateText();
	}
	return true;
}

void VulkanGLTFSampleViewer::tickEnvironmentBake()
{
	const EnvironmentIblBakeState oldState = envIblBaker_.getState();
	envIblBaker_.tick();
	const EnvironmentIblBakeState state = envIblBaker_.getState();
	if (state != oldState) envIblStatus_ = envIblBaker_.getStateText();

	if (state == EnvironmentIblBakeState::Done || state == EnvironmentIblBakeState::CacheHit) {
		const auto& result = envIblBaker_.getLastResult();
		if (!result.success) {
			envIblStatus_ = result.errorText.empty() ? "Environment bake failed" : result.errorText;
			envIblApplyWhenDone_ = false;
			return;
		}
		envIblStatus_ = result.statusText.empty() ? envIblBaker_.getStateText() : result.statusText;

		if (!envIblApplyWhenDone_) return;
		envIblApplyWhenDone_ = false;

		refreshEnvironmentAssetList();
		enviromentName_ = result.selectionName;
		if (!reloadEnviroment()) {
			envIblStatus_ = "Environment baked but reload failed";
			return;
		}
		envIblStatus_ = result.cacheHit ? "Environment cache hit and applied" : "Environment baked and applied";
	}
	else if (state == EnvironmentIblBakeState::Failed) {
		const auto& result = envIblBaker_.getLastResult();
		envIblStatus_ = result.errorText.empty() ? "Environment bake failed" : result.errorText;
		envIblApplyWhenDone_ = false;
	}
}

#pragma region SceneManagement
bool VulkanGLTFSampleViewer::rebuildSceneModels(tinygltf::Model& gltfCamera, bool showProgress)
{
	if (!sceneManager_ || !sceneResourceFactory_) return false;
	tinygltf::Model floorGltf, mainGltf;
	if (!LoadGltfModelFromFile(floorGltf, getAssetPath() + "models/plane.gltf")) return false;

	const std::string mainModelPath = ResolveModelFilePath(modelFilleName_, modelGlb_, getModelAssetPath());
	std::function<void(float)> mainLoadProgressFunc = nullptr;
	if (showProgress) {
		ModelLoadProgress modelLoadProgress;
		if (modelLoadProgress.begin("Loading glTF", mainModelPath)) {
			mainLoadProgressFunc = [&modelLoadProgress](float value) {
				modelLoadProgress.setProgress(value);
			};
		}
		if (!LoadGltfModelFromFile(mainGltf, mainModelPath, std::move(mainLoadProgressFunc))) {
			modelLoadProgress.end();
			return false;
		}
		modelLoadProgress.end();
	}
	else {
		if (!LoadGltfModelFromFile(mainGltf, mainModelPath, std::move(mainLoadProgressFunc))) {
			return false;
		}
	}

	gltfCamera = mainGltf;

	lightMgr_->load(mainGltf);

	for (const auto& modelHandle : sceneModels_) sceneManager_->retireModel(modelHandle, rgFrameIndex_);
	sceneModels_.clear();
	model_.reset();

	std::vector<HAnimatedModel> newModels;
	auto retireNewModelsOnFailure = [&]() -> bool {
		for (const auto& modelHandle : newModels) sceneManager_->retireModel(modelHandle, rgFrameIndex_);
		newModels.clear();
		return false;
	};
	auto createAndLoadModel = [&](const std::string& debugName, tinygltf::Model& gltfInput) -> HAnimatedModel {
		HAnimatedModel modelHandle = sceneManager_->createModel(debugName);
		if (!modelHandle) return HAnimatedModel();
		if (!sceneResourceFactory_->loadModel(*modelHandle, gltfInput)) {
			sceneManager_->retireModel(modelHandle, rgFrameIndex_);
			return HAnimatedModel();
		}
		modelHandle->rootTransform_ = glm::mat4(1.0f);
		newModels.push_back(modelHandle);
		return modelHandle;
	};

	const HAnimatedModel mainModel = createAndLoadModel(BuildModelDebugName(modelFilleName_), mainGltf);
	if (!mainModel) return retireNewModelsOnFailure();

	const HAnimatedModel floorModel = createAndLoadModel("plane", floorGltf);
	if (!floorModel) return retireNewModelsOnFailure();

	for (const auto& extraModel : extraModelFiles_) {
		if (extraModel.empty()) continue;

		tinygltf::Model extraGltf;
		if (!LoadModelByNameOrPath(extraGltf, extraModel, false, getModelAssetPath())) return retireNewModelsOnFailure();
		if (!createAndLoadModel(BuildModelDebugName(extraModel), extraGltf)) return retireNewModelsOnFailure();
	}

	sceneModels_ = newModels;
	if (sceneModels_.empty()) return false;

	const BoundingBox mainModelBBox = sceneModels_[0]->getWorldBBox().transform(sceneModels_[0]->rootTransform_);
	model_ = sceneModels_[0];
	if (sceneModels_.size() > 1) sceneModels_[1]->rootTransform_ = sceneModels_[1]->makeGroundTransformForTargetBBox(mainModelBBox, floorScaleXZ_, floorYOffset_);
	
	constantValue_.useSkeleton() = 0;
	for (const auto& sceneModel : sceneModels_) {
		if (sceneModel && sceneModel->hasSkin()) {
			constantValue_.useSkeleton() = 1;
			break;
		}
	}
	return true;
}
void VulkanGLTFSampleViewer::refreshSceneAfterModelReload(tinygltf::Model& gltfCamera, bool rebuildPipelines, bool forceReloadEnvironment)
{
	if (rebuildPipelines) preparePipelines();

	const BoundingBox bbox = getSceneBoundingBox();
	userCamera_ = cameraFac_->creatCamera((float)width / (float)height, bbox.min, bbox.max, gltfCamera);

	std::vector<SceneDrawBatch> sceneBatches;
	buildSceneDrawBatches(sceneBatches);
	bool hasTransmission = false;
	for (const auto& batch : sceneBatches) {
		if (!batch.drawables.transmissionQueue_.empty()) {
			hasTransmission = true;
			break;
		}
	}
	EnvTransmissionSource transmissionSource{};
	if (hasTransmission) {
		// RG 主路径只依赖独立 transmission 目标，避免与 legacy 对比路径共享同一离屏资源。
		createRgTransmissionFramebuffer();
		transmissionSource = GetTransmissionSource(rgTransmissionFramebuffer_, isMSAAEnabled());
	}
	else if (rgTransmissionFramebuffer_)
	{
		rgTransmissionFramebuffer_->destroy();
		rgTransmissionFramebuffer_.reset();
	}

	const bool transmissionChanged = (hasTransmission != hasTransmission_);
	if (forceReloadEnvironment || transmissionChanged) {
		const EnvTransmissionSource* transmissionSourcePtr =
			(transmissionSource.image != VK_NULL_HANDLE) ? &transmissionSource : nullptr;
		EnviromentImagesPath envImgsPath{};
		if (!resolveEnviromentImagesPath(enviromentName_, envImgsPath)) {
			refreshEnvironmentAssetList();
			resolveEnviromentImagesPath(enviromentName_, envImgsPath);
		}
		if (isEnviromentImagesPathValid(envImgsPath)) enviroment_->load(envImgsPath, transmissionSourcePtr);
	}
	hasTransmission_ = hasTransmission;
	// 模型重载会重建 Camera/Material/Model 描述符集，RG 录制的旧命令会继续绑定旧句柄。
	// 这里在重载模型时一并重建 RG，保证后续录制使用最新 descriptor set。
	const bool graphNeedsRebuild = transmissionChanged || rebuildPipelines;
	if (graphNeedsRebuild) {
		destroyRenderGraph();
	}

	std::vector<VkWriteDescriptorSet> writeDescriptorSet;
	userCamera_->uploadDescriptorSet2Gpu(writeDescriptorSet);
	lightMgr_->uploadDescriptorSet2Gpu(writeDescriptorSet);
	enviroment_->uploadDescriptorSet2Gpu(writeDescriptorSet);
	if (skyBox_) {
		sceneManager_->materialArray().uploadDescriptorSet2GpuForModel(
			*skyBox_,
			writeDescriptorSet);
		skyBox_->uploadSkinDescriptorSet2Gpu(writeDescriptorSet);
	}
	for (auto& sceneModel : sceneModels_) {
		if (!sceneModel) continue;
		sceneManager_->materialArray().uploadDescriptorSet2GpuForModel(
			*sceneModel,
			writeDescriptorSet);
		sceneModel->uploadSkinDescriptorSet2Gpu(writeDescriptorSet);
	}
	vkUpdateDescriptorSets(device, static_cast<uint32_t>(writeDescriptorSet.size()), writeDescriptorSet.data(), 0, nullptr);
	if (gpuDrivenResources_ && gpuDrivenResources_->isReady() && gpuDrivenEnabled_ && gpuDrivenSupported_) {
		gpuDrivenResources_->rebuildStaticResources(*sceneManager_, sceneModels_);
	}
	syncAllFlightFrameResources();
	applyDebugLabelsToSceneResources();

	if (graphNeedsRebuild && rgGraph_) {
		// Transmission 路径或描述符句柄变化都会影响 RG 录制结果，立即重建。
		initRenderGraph();
	}
}

bool VulkanGLTFSampleViewer::initScene()
{
	refreshEnvironmentAssetList();

	const int uniformAllocCount = 256;
	const int storageAllocCount = 1024;
	const int samplerAllocCount = 1024;
	std::vector<VkDescriptorPoolSize> poolSizes = {
		vks::initializers::descriptorPoolSize(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, uniformAllocCount),
		vks::initializers::descriptorPoolSize(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, storageAllocCount),
		vks::initializers::descriptorPoolSize(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, samplerAllocCount),
	};
	const int maxSetCount = uniformAllocCount + storageAllocCount + samplerAllocCount;
	VkDescriptorPoolCreateInfo descriptorPoolInfo = vks::initializers::descriptorPoolCreateInfo(poolSizes, maxSetCount);
	descriptorPoolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
	VK_CHECK_RESULT(vkCreateDescriptorPool(device, &descriptorPoolInfo, nullptr, &descriptorPool));
	
	enviroment_ = std::make_shared<Enviroment>(vulkanDevice, descriptorPool, queue, textureCommandTaskManager_.get());
	lightMgr_ = std::make_shared<LightManager>(vulkanDevice, descriptorPool);
	cameraFac_ = std::make_shared<CameraFactory>(vulkanDevice, descriptorPool);
	mtlFac_ = std::make_shared<MaterialFactory>(vulkanDevice, descriptorPool);
	if (!sceneResourceFactory_) sceneResourceFactory_ = std::make_unique<SceneResourceFactory>();
	if (!sceneManager_) sceneManager_ = std::make_unique<SceneManager>();
	sceneResourceFactory_->setContext(vulkanDevice, queue, mtlFac_.get(), sceneManager_.get(), textureCommandTaskManager_.get());
	sceneManager_->setDevice(device);
	sceneManager_->setModelCreateContext(vulkanDevice, descriptorPool, queue);
	sceneManager_->clear();

	sceneModels_.clear();
	model_.reset();
	skyBox_ = sceneManager_->createModel("Sky");

	tinygltf::Model gltfCamera, gltfSkybox;
	if (!LoadGltfModelFromFile(gltfSkybox, getAssetPath() + "models/cube.gltf")) return false;
	if (!rebuildSceneModels(gltfCamera, false)) return false;

	if (!skyBox_ || !sceneResourceFactory_ || !sceneResourceFactory_->loadModel(*skyBox_, gltfSkybox, true)) return false;
	skyBox_->rootTransform_ = glm::mat4(1.0f);
	refreshSceneAfterModelReload(gltfCamera, false, true);
	return true;
}
void VulkanGLTFSampleViewer::createRgTransmissionFramebuffer()
{
	if (!rgTransmissionFramebuffer_) rgTransmissionFramebuffer_ = std::make_shared<vks::Framebuffer>(vulkanDevice);
	rgTransmissionFramebuffer_->destroy();

	rgTransmissionFramebuffer_->width = width;
	rgTransmissionFramebuffer_->height = height;
	if (isMSAAEnabled())
	{
		rgTransmissionFramebuffer_->addAttachment(vks::makeAttachmentCreateInfo(
			width, height, swapChain.colorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT, sampleCount_,
			VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_DONT_CARE,
			VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
		));
		rgTransmissionFramebuffer_->addAttachment(vks::makeAttachmentCreateInfo(
			width, height, swapChain.colorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_SAMPLE_COUNT_1_BIT,
			VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_STORE,
			VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
		), true);
		rgTransmissionFramebuffer_->addAttachment(vks::makeAttachmentCreateInfo(
			width, height, depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, sampleCount_,
			VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_DONT_CARE,
			VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
		));
	}
	else
	{
		rgTransmissionFramebuffer_->addAttachment(vks::makeAttachmentCreateInfo(
			width, height, swapChain.colorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, sampleCount_,
			VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
			VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
		));
		rgTransmissionFramebuffer_->addAttachment(vks::makeAttachmentCreateInfo(
			width, height, depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, sampleCount_,
			VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_DONT_CARE,
			VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
		));
	}

	std::vector<VkSubpassDependency> dependencies(2);
	{
		// Depth attachment
		auto& dependencies_0 = dependencies[0];
		dependencies_0.srcSubpass = VK_SUBPASS_EXTERNAL;
		dependencies_0.dstSubpass = 0;
		dependencies_0.srcStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dependencies_0.dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dependencies_0.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		dependencies_0.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
		dependencies_0.dependencyFlags = 0;

		// Color attachment
		auto& dependencies_1 = dependencies[1];
		dependencies_1.srcSubpass = VK_SUBPASS_EXTERNAL;
		dependencies_1.dstSubpass = 0;
		dependencies_1.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependencies_1.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependencies_1.srcAccessMask = 0;
		dependencies_1.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;
		dependencies_1.dependencyFlags = 0;
	}
	rgTransmissionFramebuffer_->createRenderPass(dependencies);
	if (debugLabel_) {
		debugLabel_->setRenderPass(rgTransmissionFramebuffer_->renderPass, "RG.Transmission.RenderPass");
		debugLabel_->setFramebuffer(rgTransmissionFramebuffer_->framebuffer, "RG.Transmission.Framebuffer");
		for (size_t i = 0; i < rgTransmissionFramebuffer_->attachments.size(); ++i) {
			auto& attachment = rgTransmissionFramebuffer_->attachments[i];
			debugLabel_->setImage(attachment.image, "RG.Transmission.Attachment." + std::to_string(i) + ".Image");
			debugLabel_->setImageView(attachment.view, "RG.Transmission.Attachment." + std::to_string(i) + ".View");
		}
	}
}
#if !GLTF_USE_RENDERGRAPH
void VulkanGLTFSampleViewer::createOpaqueFramebuffer()
{
	if (!opaqueFramebuffer_) opaqueFramebuffer_ = std::make_shared<vks::Framebuffer>(vulkanDevice);
	opaqueFramebuffer_->destroy();

	opaqueFramebuffer_->width = width;
	opaqueFramebuffer_->height = height;
	if (isMSAAEnabled())
	{
		opaqueFramebuffer_->addAttachment(vks::makeAttachmentCreateInfo(
			width, height, swapChain.colorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT, sampleCount_,
			VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_DONT_CARE,
			VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
		));
		opaqueFramebuffer_->addAttachment(vks::makeAttachmentCreateInfo(
			width, height, swapChain.colorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_SAMPLE_COUNT_1_BIT,
			VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_ATTACHMENT_STORE_OP_STORE,
			VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
		), true);
		opaqueFramebuffer_->addAttachment(vks::makeAttachmentCreateInfo(
			width, height, depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, sampleCount_,
			VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_DONT_CARE,
			VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
		));
	}
	else
	{
		opaqueFramebuffer_->addAttachment(vks::makeAttachmentCreateInfo(
			width, height, swapChain.colorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, sampleCount_,
			VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_STORE,
			VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
		));
		opaqueFramebuffer_->addAttachment(vks::makeAttachmentCreateInfo(
			width, height, depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, sampleCount_,
			VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_STORE_OP_DONT_CARE,
			VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
		));
	}

	std::vector<VkSubpassDependency> dependencies(2);
	{
		// Depth attachment
		auto& dependencies_0 = dependencies[0];
		dependencies_0.srcSubpass = VK_SUBPASS_EXTERNAL;
		dependencies_0.dstSubpass = 0;
		dependencies_0.srcStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dependencies_0.dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		dependencies_0.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		dependencies_0.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
		dependencies_0.dependencyFlags = 0;

		// Color attachment
		auto& dependencies_1 = dependencies[1];
		dependencies_1.srcSubpass = VK_SUBPASS_EXTERNAL;
		dependencies_1.dstSubpass = 0;
		dependencies_1.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependencies_1.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependencies_1.srcAccessMask = 0;
		dependencies_1.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;
		dependencies_1.dependencyFlags = 0;
	}
	opaqueFramebuffer_->createRenderPass(dependencies);
	if (debugLabel_) {
		debugLabel_->setRenderPass(opaqueFramebuffer_->renderPass, "OpaquePass.RenderPass");
		debugLabel_->setFramebuffer(opaqueFramebuffer_->framebuffer, "OpaquePass.Framebuffer");
		for (size_t i = 0; i < opaqueFramebuffer_->attachments.size(); ++i) {
			auto& attachment = opaqueFramebuffer_->attachments[i];
			debugLabel_->setImage(attachment.image, "OpaquePass.Attachment." + std::to_string(i) + ".Image");
			debugLabel_->setImageView(attachment.view, "OpaquePass.Attachment." + std::to_string(i) + ".View");
		}
	}
}
#endif

void VulkanGLTFSampleViewer::applyDebugLabelsToSceneResources()
{
	if (!debugLabel_) return;
	debugLabel_->setDevice(device);
	if (userCamera_) {
		for (uint32_t frameIndex = 0; frameIndex < kMaxFramesInFlight; ++frameIndex) {
			userCamera_->setFrameIndex(frameIndex);
			debugLabel_->setBuffer(userCamera_->getUniformBuffer().buffer, "Camera.Frame." + std::to_string(frameIndex) + ".UBO");
		}
	}
	if (lightMgr_) {
		for (uint32_t frameIndex = 0; frameIndex < kMaxFramesInFlight; ++frameIndex) {
			lightMgr_->setFrameIndex(frameIndex);
			debugLabel_->setBuffer(lightMgr_->getStorageBuffer().buffer, "Light.Frame." + std::to_string(frameIndex) + ".SSBO");
		}
	}
	if (enviroment_) {
		for (uint32_t frameIndex = 0; frameIndex < kMaxFramesInFlight; ++frameIndex) {
			enviroment_->setFrameIndex(frameIndex);
			debugLabel_->setBuffer(enviroment_->getUniformBuffer().buffer, "Environment.Frame." + std::to_string(frameIndex) + ".UBO");
		}
	}
	if (userCamera_) userCamera_->setFrameIndex(rgFrameIndex_);
	if (lightMgr_) lightMgr_->setFrameIndex(rgFrameIndex_);
	if (enviroment_) enviroment_->setFrameIndex(rgFrameIndex_);

	auto labelModelResources = [&](const HAnimatedModel& model, const std::string& baseName) {
		if (!model) return;
		const Geometry* geometry = model->geometry_.get();
		if (geometry) {
			debugLabel_->setBuffer(geometry->vertexBuffer.buffer, baseName + ".VertexBuffer");
			debugLabel_->setBuffer(geometry->indexBuffer.buffer, baseName + ".IndexBuffer");
		}
		for (size_t texIdx = 0; texIdx < model->textures_.size(); ++texIdx) {
			const vks::Texture2D* texture = model->textures_[texIdx].get();
			if (!texture) continue;
			debugLabel_->setTexture(*texture, baseName + ".Texture." + std::to_string(texIdx));
		}
		for (size_t mtlIdx = 0; mtlIdx < model->materials_.size(); ++mtlIdx) {
			const Material* material = model->materials_[mtlIdx].get();
			if (!material) continue;
			debugLabel_->setBuffer(material->uniformBuffer.buffer, baseName + ".Material." + std::to_string(mtlIdx) + ".UBO");
		}
	};

	labelModelResources(skyBox_, "Sky");

	for (size_t i = 0; i < sceneModels_.size(); ++i) {
		const auto& modelHandle = sceneModels_[i];
		if (!modelHandle) continue;
		const std::string* debugName = sceneManager_ ? sceneManager_->tryGetModelDebugName(modelHandle) : nullptr;
		const std::string baseName = "SceneModel." + std::to_string(i) + "." + (debugName ? *debugName : "Model");
		labelModelResources(modelHandle, baseName);
	}
	if (gpuDrivenResources_) gpuDrivenResources_->applyDebugLabels(debugLabel_.get());
}

void VulkanGLTFSampleViewer::syncAllFlightFrameResources()
{
	const uint32_t activeFrameIndex = rgFrameIndex_ % kMaxFramesInFlight;

	// 统一在重建后主动填充所有 flight 帧数据，避免某一帧首次切换时命中未初始化的 UBO/SSBO/Indirect 缓冲。
	for (uint32_t frameIndex = 0; frameIndex < kMaxFramesInFlight; ++frameIndex) {
		if (userCamera_) {
			userCamera_->setFrameIndex(frameIndex);
			userCamera_->uploadParams2Gpu();
		}
		if (lightMgr_) {
			lightMgr_->setFrameIndex(frameIndex);
			lightMgr_->uploadParams2Gpu();
		}
		if (enviroment_) {
			enviroment_->setFrameIndex(frameIndex);
			enviroment_->uploadParams2Gpu();
		}
		if (skyBox_) {
			skyBox_->setFrameIndex(frameIndex);
			skyBox_->setAnimationTime(animationTime_);
		}
		for (auto& modelHandle : sceneModels_) {
			if (!modelHandle) continue;
			modelHandle->setFrameIndex(frameIndex);
			modelHandle->setAnimationTime(animationTime_);
		}
	}

	if (gpuDrivenEnabled_ && gpuDrivenResources_ && gpuDrivenResources_->isReady() && sceneManager_) {
		const glm::mat4 viewMatrix = userCamera_ ? userCamera_->getViewMatrix() : glm::mat4(1.0f);
		for (uint32_t frameIndex = 0; frameIndex < kMaxFramesInFlight; ++frameIndex) {
			if (!gpuDrivenResources_->updatePerFrameResources(frameIndex, *sceneManager_, sceneModels_, viewMatrix)) {
				gpuDrivenEnabled_ = false;
				break;
			}
		}
	}

	if (userCamera_) userCamera_->setFrameIndex(activeFrameIndex);
	if (lightMgr_) lightMgr_->setFrameIndex(activeFrameIndex);
	if (enviroment_) enviroment_->setFrameIndex(activeFrameIndex);
	if (skyBox_) skyBox_->setFrameIndex(activeFrameIndex);
	for (auto& modelHandle : sceneModels_) {
		if (!modelHandle) continue;
		modelHandle->setFrameIndex(activeFrameIndex);
	}
}

BoundingBox VulkanGLTFSampleViewer::getSceneBoundingBox() const
{
	BoundingBox bbox;
	for (const auto& modelHandle : sceneModels_) {
		if (!modelHandle) continue;
		bbox.merge(modelHandle->getWorldBBox().transform(modelHandle->rootTransform_));
	}
	return bbox;
}

bool VulkanGLTFSampleViewer::reloadEnviroment()
{
	refreshEnvironmentAssetList();

	EnviromentImagesPath envImgsPath{};
	const std::string requestedEnv = enviromentName_;
	bool fallbackToNeutral = false;
	if (!resolveEnviromentImagesPath(enviromentName_, envImgsPath)) {
		const auto neutralIt = std::find(enviromentDisplayNames_.begin(), enviromentDisplayNames_.end(), "neutral");
		if (neutralIt != enviromentDisplayNames_.end()) enviromentName_ = *neutralIt;
		fallbackToNeutral = true;
		if (!resolveEnviromentImagesPath(enviromentName_, envImgsPath)) {
			envIblStatus_ = "Environment reload failed: no valid environment assets";
			return false;
		}
	}

	EnvTransmissionSource transmissionSource{};
	if (hasTransmission_) {
		createRgTransmissionFramebuffer();
		transmissionSource = GetTransmissionSource(rgTransmissionFramebuffer_, isMSAAEnabled());
	}
	const EnvTransmissionSource* transmissionSourcePtr =
		(transmissionSource.image != VK_NULL_HANDLE) ? &transmissionSource : nullptr;
	enviroment_->load(envImgsPath, transmissionSourcePtr);

	std::vector<VkWriteDescriptorSet> writeDescriptorSet;
	enviroment_->uploadDescriptorSet2Gpu(writeDescriptorSet);
	vkUpdateDescriptorSets(device, writeDescriptorSet.size(), writeDescriptorSet.data(), 0, nullptr);
	if (fallbackToNeutral) envIblStatus_ = "Environment missing (" + requestedEnv + "), fallback to neutral";
	return true;
}
bool VulkanGLTFSampleViewer::reloadModel()
{
	tinygltf::Model gltfCamera;
	if (!rebuildSceneModels(gltfCamera, true)) return false;
	refreshSceneAfterModelReload(gltfCamera, true, false);
	return true;
}
#pragma endregion

#pragma region PipelinesAndShadows
void VulkanGLTFSampleViewer::preparePipelines()
{
	GLTFPipelineConfig cfg;
	cfg.device = device;
	cfg.renderPass = mainPass_.renderPass;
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
	assert(shaderMgr_);
	shaderMgr_->configure(device, cfg.shaderDir);
	cfg.loadShader = [this](const std::string& shaderName, const ShaderMacros& macros) {
		return shaderMgr_->loadShaderStage(shaderName, macros);
	};

	assert(pipelineMgr_);
	SAFE_ASSERT(pipelineMgr_->configure(cfg));

	SAFE_ASSERT(pipelineMgr_->ensureModelPipeline(constantValue_, cfg.modelMacros));
	const auto linearConstant = constantValue_.withToneMap(TONEMAP_LINEAR);
	SAFE_ASSERT(pipelineMgr_->ensureModelPipeline(linearConstant, cfg.modelMacros));

	SAFE_ASSERT(pipelineMgr_->ensureSkyboxPipeline(constantValue_, cfg.skyboxMacros));
	SAFE_ASSERT(pipelineMgr_->ensureSkyboxPipeline(linearConstant, cfg.skyboxMacros));

	if (debugLabel_) {
		const auto* mdlPipe = pipelineMgr_->findModelPipeline(constantValue_, cfg.modelMacros);
		const auto* mdlLinearPipe = pipelineMgr_->findModelPipeline(linearConstant, cfg.modelMacros);
		const auto* skyPipe = pipelineMgr_->findSkyboxPipeline(constantValue_, cfg.skyboxMacros);
		const auto* skyLinearPipe = pipelineMgr_->findSkyboxPipeline(linearConstant, cfg.skyboxMacros);
		if (mdlPipe) {
			debugLabel_->setPipelineLayout(mdlPipe->layout, "Model.PipelineLayout");
			debugLabel_->setPipeline(mdlPipe->solid, "Model.Pipeline.Solid");
			debugLabel_->setPipeline(mdlPipe->wireframe, "Model.Pipeline.Wireframe");
		}
		if (mdlLinearPipe) {
			debugLabel_->setPipeline(mdlLinearPipe->solid, "Model.Pipeline.Linear.Solid");
			debugLabel_->setPipeline(mdlLinearPipe->wireframe, "Model.Pipeline.Linear.Wireframe");
		}
		if (skyPipe) {
			debugLabel_->setPipelineLayout(skyPipe->layout, "Sky.PipelineLayout");
			debugLabel_->setPipeline(skyPipe->solid, "Sky.Pipeline.Solid");
			debugLabel_->setPipeline(skyPipe->wireframe, "Sky.Pipeline.Wireframe");
		}
		if (skyLinearPipe) {
			debugLabel_->setPipeline(skyLinearPipe->solid, "Sky.Pipeline.Linear.Solid");
			debugLabel_->setPipeline(skyLinearPipe->wireframe, "Sky.Pipeline.Linear.Wireframe");
		}
	}
	SAFE_ASSERT(createShadowPassResources());
	SAFE_ASSERT(createSmaaPassResources());

	if (gpuDrivenResources_) {
		gpuDrivenResources_->destroy(device, descriptorPool);
	}
	gpuDrivenEnabled_ = gpuDrivenSupported_;
	if (gpuDrivenEnabled_ && gpuDrivenResources_) {
		const std::array<VkDescriptorSetLayout, 3> sharedSetLayouts = {
			enviroment_->descriptorSetLayout,
			cameraFac_->descriptorSetLayout,
			lightMgr_->descriptorSetLayout
		};
		const uint32_t maxTextureCount = std::max<uint32_t>(1u, sceneManager_ ? sceneManager_->textureArray().size() : 1u);
		const bool created = gpuDrivenResources_->create(
			device,
			vulkanDevice,
			queue,
			descriptorPool,
			mainPass_.renderPass,
			shadowPass_.opaqueRenderPass,
			shadowPass_.cutoutRenderPass,
			pipelineCache,
			sampleCount_,
			(deviceFeatures.fillModeNonSolid == VK_TRUE),
			sharedSetLayouts,
			shaderMgr_.get(),
			modelShaderMacros_,
			constantValue_,
			maxTextureCount);
		if (!created) {
			gpuDrivenEnabled_ = false;
		}
		else if (sceneManager_) {
			gpuDrivenResources_->rebuildStaticResources(*sceneManager_, sceneModels_);
			if (debugLabel_) gpuDrivenResources_->applyDebugLabels(debugLabel_.get());
		}
	}
}
#pragma endregion

#pragma region WindowAndInput
void VulkanGLTFSampleViewer::windowResize()
{
	if (!prepared) return;
	prepared = false;
	resized = true;

	destroyRenderGraph();

	width = getDestWidth();
	height = getDestHeight();
	if (width == 0 || height == 0) {
		prepared = true;
		return;
	}

	swapChain.create(width, height, settings.vsync, settings.fullscreen);

	vkDestroyImageView(device, depthStencil.view, nullptr);
	vkDestroyImage(device, depthStencil.image, nullptr);
	vkFreeMemory(device, depthStencil.memory, nullptr);
	setupDepthStencil();

	for (auto& fb : frameBuffers) {
		vkDestroyFramebuffer(device, fb, nullptr);
	}
	setupFrameBuffer();

	if (settings.overlay) ui.resize(width, height);

	camera.updateAspectRatio((float)width / (float)height);
	windowResized();
	prepared = true;
}

void VulkanGLTFSampleViewer::windowResized()
{
	if (userCamera_ && width > 0 && height > 0) userCamera_->updateAspectRatio((float)width / (float)height);
	if (hasTransmission_) {
		// 先更新 transmission 目标，再刷新环境描述符，保证采样指向新的 resize 后图像。
		createRgTransmissionFramebuffer();
		reloadEnviroment();
	}
	if (smaaEnabled_) createSmaaPassResources();
}

void VulkanGLTFSampleViewer::mouseWheeled(short wheelDelta, bool& handled)
{
	if (ui.visible && ImGui::GetIO().WantCaptureMouse) {
		handled = true;
		return;
	}
	if (cameraFixed_) {
		handled = true;
		return;
	}
#if 0
	camera.translate(glm::vec3(0.0f, 0.0f, (float)wheelDelta * 0.0005f));
#else
	userCamera_->zoomBy(wheelDelta);
#endif
}
void VulkanGLTFSampleViewer::mouseMoved(double x, double y, int32_t mouseFlag, bool& handled)
{
	if (ui.visible && ImGui::GetIO().WantCaptureMouse) {
		handled = true;
		return;
	}
	if (cameraFixed_) {
		handled = true;
		return;
	}
#if 0
	int32_t dx = (int32_t)mousePos.x - x;
	int32_t dy = (int32_t)mousePos.y - y;

	if (mouseButtons.left) {
		camera.rotate(glm::vec3(dy * camera.rotationSpeed, -dx * camera.rotationSpeed, 0.0f));
		viewUpdated = true;
	}
	if (mouseButtons.right) {
		camera.translate(glm::vec3(-0.0f, 0.0f, dy * .005f * camera.movementSpeed));
		viewUpdated = true;
	}
	if (mouseButtons.middle) {
		camera.translate(glm::vec3(-dx * 0.005f * camera.movementSpeed, -dy * 0.005f * camera.movementSpeed, 0.0f));
		viewUpdated = true;
	}
	mousePos = glm::vec2((float)x, (float)y);
#else
	glm::vec2 newMouse(x, y);
	if (mouseFlag & MK_LBUTTON)
	{
		float deltaPhi = newMouse.x - mouseState.position.x;
		float deltaTheta = newMouse.y - mouseState.position.y;
		userCamera_->orbit(deltaPhi, deltaTheta);
		handled = true;
	}
	else if (mouseFlag & MK_RBUTTON)
	{
		float deltaX = newMouse.x - mouseState.position.x;
		float deltaY = -(newMouse.y - mouseState.position.y);
		userCamera_->pan(deltaX, deltaY);
		handled = true;
	}
#endif
}

void VulkanGLTFSampleViewer::pickMaterialAtScreenPos(float x, float y)
{
	if (!userCamera_) {
		materialEditor_.clearSelection();
		materialEditor_.setStatusMessage("Pick failed: camera unavailable");
		return;
	}

	materialEditor_.invalidateIfModelMissing(sceneModels_);
	materialEditor_.pickFromScreen(x, y, width, height, *userCamera_, sceneModels_);
}

#if defined(_WIN32)
void VulkanGLTFSampleViewer::OnHandleMessage(HWND, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	ImGuiIO& io = ImGui::GetIO();
	if (uMsg == WM_LBUTTONUP) {
		const bool altDown = (GetKeyState(VK_MENU) & 0x8000) != 0;
		if (altDown) {
			const bool uiCapturesMouse = ui.visible && io.WantCaptureMouse;
			if (!uiCapturesMouse) {
				const float mouseX = float(LOWORD(lParam));
				const float mouseY = float(HIWORD(lParam));
				pickMaterialAtScreenPos(mouseX, mouseY);
			}
			return;
		}
	}

	if (!ui.visible) return;
	if (!io.WantCaptureKeyboard) return;

	if (uMsg == WM_CHAR) {
		if (wParam > 0 && wParam < 0x10000) {
			io.AddInputCharacter((unsigned short)wParam);
		}
		return;
	}
	if (wParam < 256 && (uMsg == WM_KEYDOWN || uMsg == WM_SYSKEYDOWN)) {
		io.KeysDown[wParam] = true;
		return;
	}
	if (wParam < 256 && (uMsg == WM_KEYUP || uMsg == WM_SYSKEYUP)) {
		io.KeysDown[wParam] = false;
		return;
	}
}
#endif

#pragma endregion



