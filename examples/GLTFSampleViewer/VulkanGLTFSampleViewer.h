#pragma once
#include "GltfShaderStruct.h"
#include "Material.h"
#include "AnimatedModel.h"
#include "Camera.h"
#include "Light.h"
#include "Enviroment.h"
#include "VulkanFrameBuffer.hpp"
#include "GLTFPipelineManager.h"
#include "GLTFShaderManager.h"
#include "GLTFDebugLabelHelper.h"
#include <array>
#include <memory>

#ifndef GLTF_USE_RENDERGRAPH
#define GLTF_USE_RENDERGRAPH 1
#endif

namespace crg
{
	class FrameGraph;
	struct GraphContext;
	class ResourceHandler;
	class RunnableGraph;
	class RecordContext;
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

struct SceneModelInstance
{
	AnimatedModelPtr model;
	glm::mat4 rootTransform = glm::mat4(1.0f);
	std::string debugName;
};

struct SceneDrawBatch
{
	AnimatedModel* model = nullptr;
	DrawableQueueGroup drawables;
};

struct ShadowPassResources
{
	uint32_t mapSize = 1024;
	CameraUniforms cameraParams{};
	std::shared_ptr<vks::Framebuffer> framebuffer;
	vks::Buffer cameraUniformBuffer;
	VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
	VkDescriptorSet cameraDescriptorSet = VK_NULL_HANDLE;
	VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
	VkPipeline pipeline = VK_NULL_HANDLE;
	bool zHysteresisValid = false;
	float zNearDepth = 0.0f;
	float zFarDepth = 0.0f;

	void destroy(VkDevice device, VkDescriptorPool descriptorPool);
};

class VulkanGLTFSampleViewer : public VulkanExampleBase
{
public:
	bool wireframe_ = false;
	bool showEnviromentMap_ = true;

	ConstantValue constantValue_;
	std::unique_ptr<GLTFPipelineManager> pipelineMgr_;
	std::unique_ptr<GLTFShaderManager> shaderMgr_;
	std::unique_ptr<GLTFDebugLabelHelper> debugLabel_;
	std::unique_ptr<crg::GraphContext> rgContext_;
	std::unique_ptr<crg::ResourceHandler> rgResources_;
	std::unique_ptr<crg::FrameGraph> rgGraph_;
	std::unique_ptr<crg::RunnableGraph> rgRunnable_;

	MaterialFactoryPtr mtlFac_;
	CameraFactoryPtr cameraFac_;
	CameraPtr userCamera_;
	LightManagerPtr lightMgr_;
	EnviromentPtr enviroment_;
	AnimatedModelPtr model_, skyBox_;
	std::vector<SceneModelInstance> sceneModels_;
	std::vector<std::string> extraModelFiles_;

	float animationTime_ = 0.0f;
	bool cameraFixed_ = false;
	std::string modelFilleName_, enviromentName_;
	bool modelGlb_ = false;
	glm::vec2 floorScaleXZ_ = glm::vec2(2.0f, 2.0f);
	float floorYOffset_ = 0.0f;
	bool shadowTexelSnapping_ = true;
	bool shadowZHysteresis_ = true;
	float shadowZDeadZoneRatio_ = 0.0025f;
	float shadowZNearTightenRatio_ = 0.03f;
	float shadowZFarTightenRatio_ = 0.05f;
	float shadowZNearTightenMinStep_ = 0.02f;
	float shadowZFarTightenMinStep_ = 0.04f;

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
	VkExtent2D attachmentSize_{};
	bool useSampleShading_ = false;
	VkSampleCountFlagBits sampleCount_ = VK_SAMPLE_COUNT_1_BIT;
	ShadowPassResources shadowPass_;

	std::shared_ptr<vks::Framebuffer> opaqueFramebuffer_;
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
	void createOpaqueFramebuffer();
	void applyDebugLabelsToSceneResources();
	BoundingBox getSceneBoundingBox() const;
	void buildSceneDrawBatches(std::vector<SceneDrawBatch>& sceneBatches) const;
	bool rebuildSceneModels(tinygltf::Model& gltfCamera);
	void refreshSceneAfterModelReload(tinygltf::Model& gltfCamera, bool rebuildPipelines, bool forceReloadEnvironment);
	bool createShadowPassResources();
	void updateShadowCamera();
	bool initScene();
	void preparePipelines();

	void prepare();
#pragma endregion

#pragma region render
	void updateScene();
	void recordShadowCasterPass(VkCommandBuffer cmd, std::vector<SceneDrawBatch>& sceneBatches);
	void recordScenePasses(VkCommandBuffer cmd, int currentBuffer);
	void drawScene(int currentBuffer);
	void myRrenderFrame();
	void render() override;
	void initRenderGraph();
	void destroyRenderGraph();
	void renderWithRenderGraph();
	void recordRenderGraphScene(crg::RecordContext& context, VkCommandBuffer cmd);
#pragma endregion

	bool reloadEnviroment();
	bool reloadModel();
	void windowResized() override;
	void OnUpdateUIOverlay(vks::UIOverlay* overlay) override;
	void loadSettingsFromIni();

	void mouseMoved(double x, double y, int32_t mouseFlag, bool& handled) override;
	void mouseWheeled(short wheelDelta, bool& handled) override;
#if defined(_WIN32)
	void OnHandleMessage(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) override;
#endif
};


