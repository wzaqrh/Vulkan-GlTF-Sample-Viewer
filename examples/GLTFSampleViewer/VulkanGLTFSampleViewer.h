#pragma once
#include "GltfShaderStruct.h"
#include "Material.h"
#include "AnimatedModel.h"
#include "Camera.h"
#include "Light.h"
#include "Enviroment.h"
#include "VulkanFrameBuffer.hpp"
#include "VulkanTexture.h"
#include "GLTFPipelineManager.h"
#include "GLTFShaderManager.h"
#include "GLTFDebugLabelHelper.h"
#include "SceneResourceFactory.h"
#include "SceneManager.h"
#include "GpuDrivenResources.h"
#include "MaterialEditor.h"
#include "EnvironmentIblBaker.h"
#include "GLTFConfig.h"
#include <array>
#include <memory>

#ifndef GLTF_USE_RENDERGRAPH
#define GLTF_USE_RENDERGRAPH 1
#endif

#ifndef GLTF_RG_USE_PURE_MAINSCENE_PASS
#define GLTF_RG_USE_PURE_MAINSCENE_PASS 1
#endif

namespace crg
{
	class FrameGraph;
	struct GraphContext;
	class ResourceHandler;
	class RunnableGraph;
	class RecordContext;
	class RenderPass;
}
namespace vks
{
	struct VulkanDevice;
	class CommandTaskManager;
}
namespace gltfviewer
{
	class TaskThreadPool;
}

struct MultiSampleTarget 
{
	struct {
		VkImage image = VK_NULL_HANDLE;
		VkImageView view = VK_NULL_HANDLE;
		VkDeviceMemory memory = VK_NULL_HANDLE;
	} color;
	struct {
		VkImage image = VK_NULL_HANDLE;
		VkImageView view = VK_NULL_HANDLE;
		VkDeviceMemory memory = VK_NULL_HANDLE;
	} depth;

	void destroy(VkDevice device);
};

struct SceneDrawBatch
{
	AnimatedModel* model = nullptr;
	DrawableQueueGroup drawables;
};

struct SceneDrawRef
{
	size_t batchIndex = 0;
	size_t drawIndex = 0;
};

struct MainPassResources
{
	VkRenderPass renderPass = VK_NULL_HANDLE;
};

struct EnviromentSourceEntry
{
	std::string selectionName;
	std::string cubeRootDir;
	std::string envName;
	std::string lutRootDir;
	bool isCache = false;
};

struct ShadowPassResources
{
	static constexpr uint32_t kMaxFramesInFlight = gltfviewer::kMaxFramesInFlight;

	uint32_t mapSize = 2048;
	uint32_t cascadeCount = SHADOW_CASCADE_MAX;
	float splitLambda = 0.6f;
	float maxDistance = 20.0f;
	VkFormat momentsFormat = VK_FORMAT_R32G32_SFLOAT;
	std::array<CameraUniforms, SHADOW_CASCADE_MAX> cascadeCameraParams{};
	VkRenderPass opaqueRenderPass = VK_NULL_HANDLE;
	VkRenderPass cutoutRenderPass = VK_NULL_HANDLE;
	VkSampler depthSampler = VK_NULL_HANDLE;
	VkImage depthImage = VK_NULL_HANDLE;
	VkDeviceMemory depthMemory = VK_NULL_HANDLE;
	VkImageView depthArrayView = VK_NULL_HANDLE;
	std::array<VkImageView, SHADOW_CASCADE_MAX> depthLayerViews{};
	VkImage momentsImage = VK_NULL_HANDLE;
	VkDeviceMemory momentsMemory = VK_NULL_HANDLE;
	VkImageView momentsArrayView = VK_NULL_HANDLE;
	std::array<VkImageView, SHADOW_CASCADE_MAX> momentsLayerViews{};
	VkImage momentsBlurImage = VK_NULL_HANDLE;
	VkDeviceMemory momentsBlurMemory = VK_NULL_HANDLE;
	VkImageView momentsBlurArrayView = VK_NULL_HANDLE;
	std::array<VkImageView, SHADOW_CASCADE_MAX> momentsBlurLayerViews{};
	std::array<VkFramebuffer, SHADOW_CASCADE_MAX> framebuffers{};
	VkRenderPass blurRenderPass = VK_NULL_HANDLE;
	std::array<VkFramebuffer, SHADOW_CASCADE_MAX> blurXFramebuffers{};
	std::array<VkFramebuffer, SHADOW_CASCADE_MAX> blurYFramebuffers{};
	VkSampler blurSampler = VK_NULL_HANDLE;
	VkDescriptorSetLayout blurDescriptorSetLayout = VK_NULL_HANDLE;
	std::array<VkDescriptorSet, SHADOW_CASCADE_MAX> blurXDescriptorSets{};
	std::array<VkDescriptorSet, SHADOW_CASCADE_MAX> blurYDescriptorSets{};
	VkPipelineLayout blurPipelineLayout = VK_NULL_HANDLE;
	VkPipeline blurXPipeline = VK_NULL_HANDLE;
	VkPipeline blurYPipeline = VK_NULL_HANDLE;
	std::array<std::array<vks::Buffer, SHADOW_CASCADE_MAX>, kMaxFramesInFlight> cameraUniformBuffers{};
	VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
	std::array<std::array<VkDescriptorSet, SHADOW_CASCADE_MAX>, kMaxFramesInFlight> cameraDescriptorSets{};
	VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
	VkPipeline pipeline = VK_NULL_HANDLE;
	VkPipeline cutoutPipeline = VK_NULL_HANDLE;
	std::array<bool, SHADOW_CASCADE_MAX> zHysteresisValidByCascade{};
	std::array<float, SHADOW_CASCADE_MAX> zNearDepthByCascade{};
	std::array<float, SHADOW_CASCADE_MAX> zFarDepthByCascade{};

	bool createDepthImage(VkDevice device, vks::VulkanDevice* vulkanDevice, VkFormat depthFormat);
	bool createDepthImageViews(VkDevice device, VkFormat depthFormat);
	bool createMomentsImage(VkDevice device, vks::VulkanDevice* vulkanDevice);
	bool createMomentsImageViews(VkDevice device);
	bool createMomentsBlurImage(VkDevice device, vks::VulkanDevice* vulkanDevice);
	bool createMomentsBlurImageViews(VkDevice device);
	bool createDepthSampler(VkDevice device);
	bool createBlurSampler(VkDevice device);
	bool createRenderPass(VkDevice device, VkFormat depthFormat);
	bool createBlurRenderPass(VkDevice device);
	bool createFramebuffers(VkDevice device);
	bool createBlurFramebuffers(VkDevice device);
	bool createCascadeCameraResources(
		VkDevice device,
		vks::VulkanDevice* vulkanDevice,
		VkDescriptorPool descriptorPoolIn,
		VkDescriptorSetLayout cameraDescriptorSetLayout);
	bool createBlurDescriptors(VkDevice device, VkDescriptorPool descriptorPoolIn);
	bool createPipelineLayout(VkDevice device, const std::array<VkDescriptorSetLayout, SET_COUNT>& descriptorSetLayouts);
	bool createPipeline(
		VkDevice device,
		VkPipelineCache pipelineCache,
		GLTFShaderManager* shaderMgr,
		AnimatedModel* model,
		const ShaderMacros& shaderMacros,
		const ConstantValue& constantValue);
	bool createBlurPipeline(
		VkDevice device,
		VkPipelineCache pipelineCache,
		GLTFShaderManager* shaderMgr,
		const ShaderMacros& shaderMacros);
	void applyDebugLabels(GLTFDebugLabelHelper* debugLabel) const;
	void destroy(VkDevice device, VkDescriptorPool descriptorPool);
};

struct SMAAPassResources
{
	std::shared_ptr<vks::Framebuffer> sceneFramebuffer;
	std::shared_ptr<vks::Framebuffer> edgeFramebuffer;
	std::shared_ptr<vks::Framebuffer> blendFramebuffer;
	vks::Texture2D areaTexture;
	vks::Texture2D searchTexture;

	VkDescriptorSetLayout descriptorSetLayout = VK_NULL_HANDLE;
	VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
	VkDescriptorSet edgeDescriptorSet = VK_NULL_HANDLE;
	VkDescriptorSet blendDescriptorSet = VK_NULL_HANDLE;
	VkDescriptorSet neighborhoodDescriptorSet = VK_NULL_HANDLE;
	VkDescriptorSet debugSceneDescriptorSet = VK_NULL_HANDLE;
	VkDescriptorSet debugEdgeDescriptorSet = VK_NULL_HANDLE;
	VkDescriptorSet debugBlendDescriptorSet = VK_NULL_HANDLE;
	std::array<VkDescriptorSet, SHADOW_CASCADE_MAX> debugShadowDepthDescriptorSets{};
	std::array<VkDescriptorSet, SHADOW_CASCADE_MAX> debugShadowMomentsDescriptorSets{};

	VkPipeline edgePipeline = VK_NULL_HANDLE;
	VkPipeline blendPipeline = VK_NULL_HANDLE;
	VkPipeline neighborhoodPipeline = VK_NULL_HANDLE;
	VkPipeline debugDisplayPipeline = VK_NULL_HANDLE;
	VkPipeline edgePipelinePure = VK_NULL_HANDLE;
	VkPipeline blendPipelinePure = VK_NULL_HANDLE;
	VkPipeline neighborhoodPipelinePure = VK_NULL_HANDLE;
	VkPipeline debugDisplayPipelinePure = VK_NULL_HANDLE;
	VkRenderPass edgePipelinePurePass = VK_NULL_HANDLE;
	VkRenderPass blendPipelinePurePass = VK_NULL_HANDLE;
	VkRenderPass neighborhoodPipelinePurePass = VK_NULL_HANDLE;
	VkRenderPass debugDisplayPipelinePurePass = VK_NULL_HANDLE;
	bool isReady = false;
	bool isPureReady = false;

	void destroy(VkDevice device, VkDescriptorPool descriptorPool);
};

class VulkanGLTFSampleViewer : public VulkanExampleBase
{
public:
	static constexpr uint32_t kMaxFramesInFlight = gltfviewer::kMaxFramesInFlight;

	bool wireframe_ = false;
	bool showEnviromentMap_ = true;

	ConstantValue constantValue_;
	std::unique_ptr<GLTFPipelineManager> pipelineMgr_;
	std::unique_ptr<GLTFShaderManager> shaderMgr_;
	std::unique_ptr<GLTFDebugLabelHelper> debugLabel_;
	std::unique_ptr<SceneResourceFactory> sceneResourceFactory_;
	std::unique_ptr<SceneManager> sceneManager_;
	std::unique_ptr<vks::CommandTaskManager> textureCommandTaskManager_;
	std::unique_ptr<gltfviewer::TaskThreadPool> sceneDrawBatchThreadPool_;
	std::unique_ptr<GpuDrivenResources> gpuDrivenResources_;
	std::unique_ptr<crg::GraphContext> rgContext_;
	std::unique_ptr<crg::ResourceHandler> rgResources_;
	std::unique_ptr<crg::FrameGraph> rgGraph_;
	std::array<std::unique_ptr<crg::RunnableGraph>, kMaxFramesInFlight> rgRunnables_{};
	crg::RenderPass* rgMainScenePurePass_ = nullptr;
	crg::RenderPass* rgCutoutPurePass_ = nullptr;
	crg::RenderPass* rgTransmissionPurePass_ = nullptr;
	crg::RenderPass* rgTransparentPurePass_ = nullptr;
	crg::RenderPass* rgSmaaEdgePurePass_ = nullptr;
	crg::RenderPass* rgSmaaBlendPurePass_ = nullptr;
	crg::RenderPass* rgSmaaResolvePurePass_ = nullptr;
	VkRenderPass rgMainScenePurePipelinePass_ = VK_NULL_HANDLE;
	VkRenderPass rgPureUiPipelinePass_ = VK_NULL_HANDLE;
	bool rgUseLegacyMainSceneForSmaa_ = false;
	VkImageView shadowMapDescriptorView_ = VK_NULL_HANDLE;
	VkSampler shadowMapDescriptorSampler_ = VK_NULL_HANDLE;
	VkImageLayout shadowMapDescriptorLayout_ = VK_IMAGE_LAYOUT_UNDEFINED;

	MaterialFactoryPtr mtlFac_;
	CameraFactoryPtr cameraFac_;
	CameraPtr userCamera_;
	LightManagerPtr lightMgr_;
	EnviromentPtr enviroment_;
	HAnimatedModel model_, skyBox_;
	std::vector<HAnimatedModel> sceneModels_;
	std::vector<std::string> extraModelFiles_;
	std::vector<SceneDrawBatch> frameSceneDrawBatches_;
	std::vector<SceneDrawRef> frameTransmissionDrawRefs_;
	std::vector<SceneDrawRef> frameTransparentDrawRefs_;
	DrawableQueueGroup frameSkyDrawables_;
	MaterialEditor materialEditor_;
	EnvironmentIblBaker envIblBaker_;
	std::vector<EnviromentSourceEntry> enviromentSources_;
	std::vector<std::string> enviromentDisplayNames_;
	EnvironmentIblBakeConfig envIblBakeConfig_{};
	std::string envIblPanoramaPath_;
	std::string envIblStatus_;
	bool envIblApplyWhenDone_ = false;

	float animationTime_ = 0.0f;
	bool cameraFixed_ = false;
	std::string modelFilleName_, enviromentName_;
	bool modelGlb_ = false;
	glm::vec2 floorScaleXZ_ = glm::vec2(2.0f, 2.0f);
	float floorYOffset_ = 0.0f;
	bool shadowMaxDistanceAuto_ = true;
	float shadowMaxDistanceAutoValue_ = 20.0f;
	bool shadowTexelSnapping_ = true;
	bool shadowZHysteresis_ = true;
	float shadowZDeadZoneRatio_ = 0.0025f;
	float shadowZNearTightenRatio_ = 0.03f;
	float shadowZFarTightenRatio_ = 0.05f;
	float shadowZNearTightenMinStep_ = 0.02f;
	float shadowZFarTightenMinStep_ = 0.04f;
	Camera1::CameraState savedCameraState_{};
	bool savedCameraStateValid_ = false;
	std::string cameraStateStatus_;

	struct ShaderName {
		std::string vertex;
		std::string pixel;
	};
	ShaderName modelShaderName_, skyboxShaderName_;
	ShaderMacros modelShaderMacros_;
	ShaderMacros skyboxShaderMacros_;
	std::array<char, 512> shaderMacroInput_{};
	std::string shaderMacroError_;

	MultiSampleTarget multisampleTarget_;
	MainPassResources mainPass_;
	VkExtent2D attachmentSize_{};
	bool useSampleShading_ = false;
	VkSampleCountFlagBits sampleCount_ = VK_SAMPLE_COUNT_1_BIT;
	ShadowPassResources shadowPass_;
	SMAAPassResources smaaPass_;
	bool smaaEnabled_ = true;
	bool gpuDrivenSupported_ = false;
	bool gpuDrivenEnabled_ = true;
	VkPhysicalDeviceVulkan12Features gpuVulkan12Features_{ VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES };

	std::shared_ptr<vks::Framebuffer> rgTransmissionFramebuffer_;
	std::array<VkSemaphore, kMaxFramesInFlight> rgAcquireSemaphores_{};
	std::array<bool, kMaxFramesInFlight> rgFrameSubmitted_{};
	uint32_t rgFrameIndex_ = 0;
#if !GLTF_USE_RENDERGRAPH
	std::shared_ptr<vks::Framebuffer> opaqueFramebuffer_;
#endif
	bool hasTransmission_ = false;
public:
	VulkanGLTFSampleViewer();
	~VulkanGLTFSampleViewer();

	void getEnabledFeatures() override;
	std::string getSampleShadersPath() const;
	bool isMSAAEnabled() const { return sampleCount_ != VK_SAMPLE_COUNT_1_BIT; }

#pragma region prepare
	void buildCommandBuffers() override;
	void setupRenderPass() override;
	void setupMultisampleTarget();
	void setupFrameBuffer() override;

	// Prepare and initialize uniform buffer containing shader uniforms
	void initSettings();
	void createRgTransmissionFramebuffer();
#if !GLTF_USE_RENDERGRAPH
	void createOpaqueFramebuffer();
#endif
	void applyDebugLabelsToSceneResources();
	void syncAllFlightFrameResources();
	BoundingBox getSceneBoundingBox() const;
	void buildSceneDrawBatches(std::vector<SceneDrawBatch>& sceneBatches);
	void rebuildFrameSceneDrawCache();
	bool rebuildSceneModels(tinygltf::Model& gltfCamera, bool showProgress);
	void refreshSceneAfterModelReload(tinygltf::Model& gltfCamera, bool rebuildPipelines, bool forceReloadEnvironment);
	bool createShadowPassResources();
	bool createSmaaPassResources();
	void updateShadowCamera();
	bool initScene();
	void preparePipelines();

	void prepare();
#pragma endregion

#pragma region render
	void updateScene();
	void recordShadowOpaqueCasterPass(VkCommandBuffer cmd, std::vector<SceneDrawBatch>& sceneBatches);
	void recordShadowCutoutCasterPass(VkCommandBuffer cmd, std::vector<SceneDrawBatch>& sceneBatches);
	void recordShadowCasterPass(VkCommandBuffer cmd, std::vector<SceneDrawBatch>& sceneBatches);
	void recordVsmBlurPass(VkCommandBuffer cmd);
	void recordSmaaEdgePass(VkCommandBuffer cmd, uint32_t passWidth, uint32_t passHeight);
	void recordSmaaBlendPass(VkCommandBuffer cmd, uint32_t passWidth, uint32_t passHeight);
	void recordSmaaResolvePass(VkCommandBuffer cmd, VkFramebuffer outputFramebuffer, uint32_t passWidth, uint32_t passHeight, bool drawOverlay);
	void recordSmaaEdgePassPure(VkCommandBuffer cmd, uint32_t passWidth, uint32_t passHeight);
	void recordSmaaBlendPassPure(VkCommandBuffer cmd, uint32_t passWidth, uint32_t passHeight);
	void recordSmaaResolvePassPure(VkCommandBuffer cmd, uint32_t passWidth, uint32_t passHeight, bool drawOverlay);
	void recordSmaaPasses(VkCommandBuffer cmd, VkFramebuffer outputFramebuffer, uint32_t passWidth, uint32_t passHeight, bool drawOverlay);
#if !GLTF_USE_RENDERGRAPH
	void recordScenePasses(VkCommandBuffer cmd, int currentBuffer);
	void drawScene(int currentBuffer);
#endif
	void myRrenderFrame();
	void render() override;
	VkSemaphore selectAcquireSemaphore() override;
	void waitRenderGraphRunnablesIdle();
	void initRenderGraph();
	void destroyRenderGraph();
	void createRenderGraphSyncObjects();
	void destroyRenderGraphSyncObjects();
	void renderWithRenderGraph();
	void recordRenderGraphShadowOpaquePass(VkCommandBuffer cmd);
	void recordRenderGraphShadowCutoutPass(VkCommandBuffer cmd);
	void recordRenderGraphShadowPostPass(VkCommandBuffer cmd);
	void recordRenderGraphOpaquePass(VkCommandBuffer cmd);
	void recordRenderGraphMainGpuCullPassForQueue(VkCommandBuffer cmd, GpuDrivenDrawQueue queue, const char* debugCaption);
	void recordRenderGraphMainGpuCullPass(VkCommandBuffer cmd);
	void recordRenderGraphCutoutGpuCullPass(VkCommandBuffer cmd);
	void recordRenderGraphTransmissionGpuCullPass(VkCommandBuffer cmd);
	void recordRenderGraphTransparentGpuCullPass(VkCommandBuffer cmd);
	void recordRenderGraphShadowOpaqueGpuCullPass(VkCommandBuffer cmd);
	void recordRenderGraphShadowCutoutGpuCullPass(VkCommandBuffer cmd);
	void buildMainCullPlanes(std::array<glm::vec4, 6>& outPlanes) const;
	void buildShadowCullPlanes(std::array<glm::vec4, 6>& outPlanes) const;
	void recordRenderGraphMainScenePass(VkCommandBuffer cmd, int currentBufferIn);
	bool ensurePureMainScenePipelines(uint32_t passIndex);
	bool ensurePureScenePipelinesForRenderPass(VkRenderPass renderPass);
	bool ensurePureSmaaPipelines(uint32_t resolvePassIndex);
	bool ensurePureUiPipelineForRenderPass(VkRenderPass renderPass);
	bool ensurePureUiPipeline(uint32_t resolvePassIndex);
	bool syncShadowMapDescriptorForCurrentMode();
	void recordRenderGraphMainScenePassPure(VkCommandBuffer cmd, int passIndex);
	void recordRenderGraphMainScenePassPureToSmaaSceneLegacy(VkCommandBuffer cmd);
	void recordRenderGraphCutoutPassPure(VkCommandBuffer cmd, int passIndex);
	void recordRenderGraphTransmissionPassPure(VkCommandBuffer cmd, int passIndex);
	void recordRenderGraphTransparentPassPure(VkCommandBuffer cmd, int passIndex);
	void recordRenderGraphSmaaEdgePass(VkCommandBuffer cmd, uint32_t passIndex);
	void recordRenderGraphSmaaBlendPass(VkCommandBuffer cmd, uint32_t passIndex);
	void recordRenderGraphSmaaResolvePass(VkCommandBuffer cmd, uint32_t passIndex, int currentBufferIn);
#pragma endregion

	bool reloadEnviroment();
	bool reloadModel();
	void windowResize() override;
	void windowResized() override;
	void OnUpdateUIOverlay(vks::UIOverlay* overlay) override;
	void loadSettingsFromIni();
	void applyStartupArgsFromCommandLine();
	bool startEnvironmentBake(const std::string& panoramaPath, bool applyWhenDone = true);
	void tickEnvironmentBake();
	void refreshEnvironmentAssetList();
	bool resolveEnviromentImagesPath(const std::string& envSelection, EnviromentImagesPath& outPath) const;
	void pickMaterialAtScreenPos(float x, float y);
	VkDevice getVkDevice() const { return device; }
	VkQueue getGraphicsQueue() const { return queue; }

	void mouseMoved(double x, double y, int32_t mouseFlag, bool& handled) override;
	void mouseWheeled(short wheelDelta, bool& handled) override;
#if defined(_WIN32)
	void OnHandleMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) override;
#endif
};


