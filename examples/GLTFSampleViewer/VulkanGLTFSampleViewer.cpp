#include "VulkanGLTFSampleViewer.h"
#include "RenderGraph/FrameGraph.hpp"
#include "RenderGraph/FrameGraphFunctions.hpp"
#include "RenderGraph/GraphContext.hpp"
#include "RenderGraph/ResourceHandler.hpp"
#include "RenderGraph/RunnableGraph.hpp"
#include "RenderGraph/RunnablePass.hpp"
#include <filesystem>
#include <limits>
#if defined(_WIN32)
#include <windows.h>
#endif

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

	modelFilleName_ = "ToyCar";
	enviromentName_ = "neutral";
	loadSettingsFromIni();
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
void ShadowPassResources::destroy(VkDevice device)
{
	cameraUniformBuffer.destroy();
	if (framebuffer) framebuffer->destroy();
	vkSafeDestroyPipeline(device, pipeline);
	vkSafeDestroyPipelineLayout(device, pipelineLayout);
	pipeline = VK_NULL_HANDLE;
	pipelineLayout = VK_NULL_HANDLE;
	cameraDescriptorSet = VK_NULL_HANDLE;
	framebuffer.reset();
	cameraParams = {};
}
VulkanGLTFSampleViewer::~VulkanGLTFSampleViewer()
{
	destroyRenderGraph();
	if (pipelineMgr_) pipelineMgr_->destroy();
	if (shaderMgr_) shaderMgr_->destroy();
	shadowPass_.destroy(device);
	
	multisampleTarget_.destroy(this->device);
	if (opaqueFramebuffer_) opaqueFramebuffer_->destroy();

	for (auto& inst : sceneModels_) {
		if (inst.model) inst.model->destroy();
	}
	sceneModels_.clear();
	if (skyBox_) skyBox_->destroy();

	if (enviroment_) enviroment_->destroy();
	if (lightMgr_) lightMgr_->destroy();
	if (cameraFac_) cameraFac_->destroy();
	if (mtlFac_) mtlFac_->destroy();
	if (userCamera_) userCamera_->destroy();
}
void VulkanGLTFSampleViewer::getEnabledFeatures()
{
	// Fill mode non solid is required for wireframe display
	if (deviceFeatures.fillModeNonSolid) enabledFeatures.fillModeNonSolid = VK_TRUE;
}
std::string VulkanGLTFSampleViewer::getSampleShadersPath() const
{
	return VulkanExampleBase::getShadersPath() + "GLTFSampleViewer/";
}

#pragma region prepare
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
	sampleCount_ = getMaxUsableSampleCount(physicalDevice);
	//sampleCount_ = VK_SAMPLE_COUNT_1_BIT;
	ui.rasterizationSamples = sampleCount_;
}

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
	VK_CHECK_RESULT(vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass));
	if (debugLabel_) {
		debugLabel_->setDevice(device);
		debugLabel_->setRenderPass(renderPass, "MainScene.RenderPass");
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
	frameBufferCreateInfo.renderPass = renderPass;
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

static bool LoadGltfModelFromFile(tinygltf::Model& gltfMdl, const std::string& filename)
{
	gltfMdl = tinygltf::Model();

	tinygltf::TinyGLTF gltfContext;
	std::string error, warning;
	bool result;
	if (vks::tools::getFileNameExtension(filename) == "gltf") {
		result = gltfContext.LoadASCIIFromFile(&gltfMdl, &error, &warning, filename);
	}
	else {
		result = gltfContext.LoadBinaryFromFile(&gltfMdl, &error, &warning, filename);
	}
	if (!result) {
		MessageBox(NULL, ("load model file " + filename + " failed!").c_str(), "LoadGltfModelFromFile error", MB_OK);
	}
	return result;
}
static EnviromentImagesPath MakeEnvImgsPath(std::string envDir, std::string envName) 
{
	if (!envDir.empty() && envDir.back() != '/') envDir.push_back('/');
	EnviromentImagesPath eip;
	eip.lambertEnvPath = envDir + envName + "/lambertian/diffuse.ktx2";

	eip.ggxEnvPath = envDir + envName + "/ggx/specular.ktx2";
	eip.ggxLutPath = envDir + "lut_ggx.png";

	eip.charlieEnvPath = envDir + envName + "/charlie/sheen.ktx2";
	eip.charlieLutPath = envDir + "lut_charlie.png";

	eip.sheenLutPath = envDir + "lut_sheen_E.png";
	return eip;
};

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

static bool LoadModelByNameOrPath(tinygltf::Model& model, const std::string& modelNameOrPath, bool modelGlb, const std::string& modelAssetPath, std::string* resolvedPath = nullptr)
{
	const std::string path = ResolveModelFilePath(modelNameOrPath, modelGlb, modelAssetPath);
	if (resolvedPath) *resolvedPath = path;
	return LoadGltfModelFromFile(model, path);
}
bool VulkanGLTFSampleViewer::initScene()
{
	const int uniformAllocCount = 128;
	const int samplerAllocCount = 128;
	std::vector<VkDescriptorPoolSize> poolSizes = {
		vks::initializers::descriptorPoolSize(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, uniformAllocCount),
		vks::initializers::descriptorPoolSize(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, samplerAllocCount),
	};
	const int maxSetCount = uniformAllocCount + samplerAllocCount;
	VkDescriptorPoolCreateInfo descriptorPoolInfo = vks::initializers::descriptorPoolCreateInfo(poolSizes, maxSetCount);
	VK_CHECK_RESULT(vkCreateDescriptorPool(device, &descriptorPoolInfo, nullptr, &descriptorPool));

	enviroment_ = std::make_shared<Enviroment>(vulkanDevice, descriptorPool, queue);
	lightMgr_ = std::make_shared<LightManager>(vulkanDevice, descriptorPool);
	cameraFac_ = std::make_shared<CameraFactory>(vulkanDevice, descriptorPool);
	mtlFac_ = std::make_shared<MaterialFactory>(vulkanDevice, descriptorPool);

	skyBox_ = std::make_shared<AnimatedModel>(vulkanDevice, descriptorPool, queue);
	sceneModels_.clear();

	tinygltf::Model floorGltf, mainGltf, gltfCamera, gltfSkybox;
	if (!LoadGltfModelFromFile(gltfSkybox, getAssetPath() + "models/cube.gltf")) return false;
	if (!LoadGltfModelFromFile(floorGltf, getAssetPath() + "models/plane.gltf")) return false;
	if (!LoadModelByNameOrPath(mainGltf, modelFilleName_, modelGlb_, getModelAssetPath())) return false;
	gltfCamera = mainGltf;

	skyBox_->load(gltfSkybox, *mtlFac_, true);
	lightMgr_->load(mainGltf);

	SceneModelInstance floorInst;
	floorInst.model = std::make_shared<AnimatedModel>(vulkanDevice, descriptorPool, queue);
	floorInst.rootTransform = glm::mat4(1.0f);
	floorInst.debugName = "plane";
	floorInst.model->load(floorGltf, *mtlFac_);
	sceneModels_.push_back(floorInst);

	SceneModelInstance mainInst;
	mainInst.model = std::make_shared<AnimatedModel>(vulkanDevice, descriptorPool, queue);
	mainInst.rootTransform = glm::mat4(1.0f);
	mainInst.debugName = BuildModelDebugName(modelFilleName_);
	mainInst.model->load(mainGltf, *mtlFac_);
	sceneModels_.push_back(mainInst);

	for (const auto& extraModel : extraModelFiles_) {
		if (extraModel.empty()) continue;

		tinygltf::Model extraGltf;
		if (!LoadModelByNameOrPath(extraGltf, extraModel, false, getModelAssetPath())) return false;

		SceneModelInstance extraInst;
		extraInst.model = std::make_shared<AnimatedModel>(vulkanDevice, descriptorPool, queue);
		extraInst.rootTransform = glm::mat4(1.0f);
		extraInst.debugName = BuildModelDebugName(extraModel);
		extraInst.model->load(extraGltf, *mtlFac_);
		sceneModels_.push_back(extraInst);
	}

	if (sceneModels_.empty()) return false;
	else if (sceneModels_.size() <= 1) {
		model_ = sceneModels_[0].model;
	}
	else {
		const BoundingBox mainModelBBox = sceneModels_[1].model->getWorldBBox().transform(sceneModels_[1].rootTransform);
		sceneModels_[0].rootTransform = sceneModels_[0].model->makeGroundTransformForTargetBBox(mainModelBBox, floorScaleXZ_ * 2.0f, floorYOffset_);
		model_ = sceneModels_[1].model;
	}

	constantValue_.useSkeleton() = 0;
	for (const auto& sceneModel : sceneModels_) {
		if (sceneModel.model && sceneModel.model->hasSkin()) {
			constantValue_.useSkeleton() = 1;
			break;
		}
	}

	const BoundingBox bbox = getSceneBoundingBox();
	userCamera_ = cameraFac_->creatCamera((float)width / (float)height, bbox.min, bbox.max, gltfCamera);

	std::vector<SceneDrawBatch> sceneBatches;
	buildSceneDrawBatches(sceneBatches);
	hasTransmission_ = false;
	for (const auto& batch : sceneBatches) {
		if (!batch.drawables.transmissionQueue_.empty()) {
			hasTransmission_ = true;
			break;
		}
	}
	if (hasTransmission_ && !opaqueFramebuffer_) createOpaqueFramebuffer();

	// however, the environment resource "https://raw.githubusercontent.com/KhronosGroup/glTF-Sample-Environments/low_resolution_hdrs/neutral.hdr" glTF-Sample-Viewer used 
	// is more lighter than https://github.com/KhronosGroup/glTF-Sample-Environments our used
	enviroment_->load(MakeEnvImgsPath(getEnviromentAssetPath(), enviromentName_), hasTransmission_ ? &opaqueFramebuffer_->attachments[isMSAAEnabled() ? 1 : 0] : nullptr);

	// write-to descriptor-sets
	std::vector<VkWriteDescriptorSet> writeDescriptorSet;
	userCamera_->uploadDescriptorSet2Gpu(writeDescriptorSet);
	lightMgr_->uploadDescriptorSet2Gpu(writeDescriptorSet);
	enviroment_->uploadDescriptorSet2Gpu(writeDescriptorSet);
	for (auto& sceneModel : sceneModels_) {
		sceneModel.model->uploadDescriptorSet2Gpu(writeDescriptorSet);
	}
	vkUpdateDescriptorSets(device, writeDescriptorSet.size(), writeDescriptorSet.data(), 0, nullptr);
	applyDebugLabelsToSceneResources();
	return true;
}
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

void VulkanGLTFSampleViewer::applyDebugLabelsToSceneResources()
{
	if (!debugLabel_) return;
	debugLabel_->setDevice(device);
	if (userCamera_) debugLabel_->setBuffer(userCamera_->uniformBuffer.buffer, "Camera.UBO");
	if (lightMgr_) debugLabel_->setBuffer(lightMgr_->uniformBuffer.buffer, "Light.UBO");
	if (enviroment_) debugLabel_->setBuffer(enviroment_->uniformBuffer.buffer, "Environment.UBO");

	if (skyBox_) {
		debugLabel_->setBuffer(skyBox_->vertices.buffer, "Sky.VertexBuffer");
		debugLabel_->setBuffer(skyBox_->indices.buffer, "Sky.IndexBuffer");
		for (size_t i = 0; i < skyBox_->images_.size(); ++i) {
			debugLabel_->setTexture(skyBox_->images_[i], "Sky.Texture." + std::to_string(i));
		}
		for (size_t i = 0; i < skyBox_->materials_.size(); ++i) {
			debugLabel_->setBuffer(skyBox_->materials_[i].uniformBuffer.buffer, "Sky.Material." + std::to_string(i) + ".UBO");
		}
	}

	for (size_t i = 0; i < sceneModels_.size(); ++i) {
		const auto& inst = sceneModels_[i];
		if (!inst.model) continue;

		const std::string baseName = "SceneModel." + std::to_string(i) + "." + inst.debugName;
		debugLabel_->setBuffer(inst.model->vertices.buffer, baseName + ".VertexBuffer");
		debugLabel_->setBuffer(inst.model->indices.buffer, baseName + ".IndexBuffer");
		for (size_t texIdx = 0; texIdx < inst.model->images_.size(); ++texIdx) {
			debugLabel_->setTexture(inst.model->images_[texIdx], baseName + ".Texture." + std::to_string(texIdx));
		}
		for (size_t mtlIdx = 0; mtlIdx < inst.model->materials_.size(); ++mtlIdx) {
			debugLabel_->setBuffer(inst.model->materials_[mtlIdx].uniformBuffer.buffer, baseName + ".Material." + std::to_string(mtlIdx) + ".UBO");
		}
	}
}

BoundingBox VulkanGLTFSampleViewer::getSceneBoundingBox() const
{
	BoundingBox bbox;
	for (const auto& inst : sceneModels_) {
		if (!inst.model) continue;
		bbox.merge(inst.model->getWorldBBox().transform(inst.rootTransform));
	}
	return bbox;
}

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

bool VulkanGLTFSampleViewer::createShadowPassResources()
{
	shadowPass_.destroy(device);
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
	if (!model_ || !lightMgr_ || !shadowPass_.cameraUniformBuffer.buffer || sceneModels_.empty()) return;

	glm::vec3 lightDir = glm::normalize(glm::vec3(-0.6f, -1.0f, -0.2f));
	for (int i = 0; i < lightMgr_->params.u_LightCount; ++i) {
		const auto& light = lightMgr_->params.u_Lights[i];
		if (light.type == LightType_Directional) {
			lightDir = glm::normalize(light.direction);
			break;
		}
	}
	if (glm::length(lightDir) < 1e-5f) lightDir = glm::normalize(glm::vec3(-0.6f, -1.0f, -0.2f));

	const BoundingBox bbox = getSceneBoundingBox();
	const glm::vec3 center = (bbox.min + bbox.max) * 0.5f;
	const glm::vec3 extent = glm::max(bbox.max - bbox.min, glm::vec3(0.001f));
	const float radius = std::max(glm::length(extent) * 0.5f, 1.0f);
	const glm::vec3 eye = center - lightDir * (radius * 2.5f);
	const glm::vec3 up = (std::abs(glm::dot(lightDir, glm::vec3(0.0f, 1.0f, 0.0f))) > 0.99f)
		? glm::vec3(1.0f, 0.0f, 0.0f)
		: glm::vec3(0.0f, 1.0f, 0.0f);
	const glm::mat4 lightView = glm::lookAt(eye, center, up);

	std::array<glm::vec3, 8> corners = {
		glm::vec3{bbox.min.x, bbox.min.y, bbox.min.z},
		glm::vec3{bbox.max.x, bbox.min.y, bbox.min.z},
		glm::vec3{bbox.min.x, bbox.max.y, bbox.min.z},
		glm::vec3{bbox.max.x, bbox.max.y, bbox.min.z},
		glm::vec3{bbox.min.x, bbox.min.y, bbox.max.z},
		glm::vec3{bbox.max.x, bbox.min.y, bbox.max.z},
		glm::vec3{bbox.min.x, bbox.max.y, bbox.max.z},
		glm::vec3{bbox.max.x, bbox.max.y, bbox.max.z},
	};
	glm::vec3 lsMin(std::numeric_limits<float>::max());
	glm::vec3 lsMax(-std::numeric_limits<float>::max());
	for (const auto& corner : corners) {
		glm::vec3 p = glm::vec3(lightView * glm::vec4(corner, 1.0f));
		lsMin = glm::min(lsMin, p);
		lsMax = glm::max(lsMax, p);
	}
	const float xyPadding = radius * 0.15f;
	const float zPadding = radius * 2.0f;
	lsMin.x -= xyPadding;
	lsMin.y -= xyPadding;
	lsMin.z -= zPadding;
	lsMax.x += xyPadding;
	lsMax.y += xyPadding;
	lsMax.z += zPadding;

	float nearPlane = std::max(0.1f, -lsMax.z);
	float farPlane = std::max(nearPlane + 1.0f, -lsMin.z);
	glm::mat4 lightProj = glm::ortho(lsMin.x, lsMax.x, lsMin.y, lsMax.y, nearPlane, farPlane);
	lightProj[1][1] *= -1.0f;

	shadowPass_.cameraParams.u_ViewMatrix = lightView;
	shadowPass_.cameraParams.u_ProjectionMatrix = lightProj;
	shadowPass_.cameraParams.u_Camera = eye;
	shadowPass_.cameraParams.u_Exposure = 1.0f;

	VK_CHECK_RESULT(shadowPass_.cameraUniformBuffer.map());
	memcpy(shadowPass_.cameraUniformBuffer.mapped, &shadowPass_.cameraParams, sizeof(shadowPass_.cameraParams));
	shadowPass_.cameraUniformBuffer.unmap();
}

bool VulkanGLTFSampleViewer::reloadEnviroment()
{
	enviroment_->load(MakeEnvImgsPath(getEnviromentAssetPath(), enviromentName_), hasTransmission_ ? &opaqueFramebuffer_->attachments[isMSAAEnabled() ? 1 : 0] : nullptr);

	std::vector<VkWriteDescriptorSet> writeDescriptorSet;
	enviroment_->uploadDescriptorSet2Gpu(writeDescriptorSet);
	vkUpdateDescriptorSets(device, writeDescriptorSet.size(), writeDescriptorSet.data(), 0, nullptr);
	return true;
}
bool VulkanGLTFSampleViewer::reloadModel()
{
	tinygltf::Model floorGltf, mainGltf, gltfCamera;
	if (!LoadGltfModelFromFile(floorGltf, getAssetPath() + "models/plane.gltf")) return false;
	if (!LoadModelByNameOrPath(mainGltf, modelFilleName_, modelGlb_, getModelAssetPath())) return false;
	gltfCamera = mainGltf;

	lightMgr_->load(mainGltf);

	for (auto& inst : sceneModels_) {
		if (inst.model) inst.model->destroy();
	}
	sceneModels_.clear();

	SceneModelInstance floorInst;
	floorInst.model = std::make_shared<AnimatedModel>(vulkanDevice, descriptorPool, queue);
	floorInst.rootTransform = glm::mat4(1.0f);
	floorInst.debugName = "plane";
	floorInst.model->load(floorGltf, *mtlFac_);
	sceneModels_.push_back(floorInst);

	SceneModelInstance mainInst;
	mainInst.model = std::make_shared<AnimatedModel>(vulkanDevice, descriptorPool, queue);
	mainInst.rootTransform = glm::mat4(1.0f);
	mainInst.debugName = BuildModelDebugName(modelFilleName_);
	mainInst.model->load(mainGltf, *mtlFac_);
	sceneModels_.push_back(mainInst);

	for (const auto& extraModel : extraModelFiles_) {
		if (extraModel.empty()) continue;

		tinygltf::Model extraGltf;
		if (!LoadModelByNameOrPath(extraGltf, extraModel, false, getModelAssetPath())) return false;

		SceneModelInstance extraInst;
		extraInst.model = std::make_shared<AnimatedModel>(vulkanDevice, descriptorPool, queue);
		extraInst.rootTransform = glm::mat4(1.0f);
		extraInst.debugName = BuildModelDebugName(extraModel);
		extraInst.model->load(extraGltf, *mtlFac_);
		sceneModels_.push_back(extraInst);
	}

	if (sceneModels_.size() <= 1) return false;

	const BoundingBox mainModelBBox = sceneModels_[1].model->getWorldBBox().transform(sceneModels_[1].rootTransform);
	sceneModels_[0].rootTransform = sceneModels_[0].model->makeGroundTransformForTargetBBox(mainModelBBox, floorScaleXZ_, floorYOffset_);
	model_ = sceneModels_[1].model;

	constantValue_.useSkeleton() = 0;
	for (const auto& sceneModel : sceneModels_) {
		if (sceneModel.model && sceneModel.model->hasSkin()) {
			constantValue_.useSkeleton() = 1;
			break;
		}
	}
	preparePipelines();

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
	if (hasTransmission && !opaqueFramebuffer_) {
		createOpaqueFramebuffer();
	}
	if (hasTransmission != hasTransmission_) {
		enviroment_->load(MakeEnvImgsPath(getEnviromentAssetPath(), enviromentName_), hasTransmission ? &opaqueFramebuffer_->attachments[isMSAAEnabled() ? 1 : 0] : nullptr);
	}
	hasTransmission_ = hasTransmission;

	// write-to descriptor-sets
	std::vector<VkWriteDescriptorSet> writeDescriptorSet;
	userCamera_->uploadDescriptorSet2Gpu(writeDescriptorSet);
	lightMgr_->uploadDescriptorSet2Gpu(writeDescriptorSet);
	enviroment_->uploadDescriptorSet2Gpu(writeDescriptorSet);
	for (auto& sceneModel : sceneModels_) {
		sceneModel.model->uploadDescriptorSet2Gpu(writeDescriptorSet);
	}
	vkUpdateDescriptorSets(device, writeDescriptorSet.size(), writeDescriptorSet.data(), 0, nullptr);
	applyDebugLabelsToSceneResources();
	return true;
}

void VulkanGLTFSampleViewer::preparePipelines()
{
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
		mtlFac_->getDescriptorSetLayout(),
		model_->skeletonDSLayout
	};
	cfg.vertexAttributes = model_->getVertexAttributesDesc();
	cfg.vertexStride = sizeof(AnimatedModel::Vertex);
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

void VulkanGLTFSampleViewer::windowResized()
{
	destroyRenderGraph();
	if (hasTransmission_) createOpaqueFramebuffer();
}

void VulkanGLTFSampleViewer::mouseWheeled(short wheelDelta, bool& handled)
{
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

#if defined(_WIN32)
void VulkanGLTFSampleViewer::OnHandleMessage(HWND, UINT uMsg, WPARAM wParam, LPARAM)
{
	ImGuiIO& io = ImGui::GetIO();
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
