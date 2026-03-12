#pragma once
#include "GLTFConfig.h"
#include "GLTFShaderConstants.h"
#include "GLTFShaderVariant.h"
#include "GpuDrivenStructs.h"
#include "SceneResourceHandle.h"
#include "gltfShaderStruct.h"
#include "vulkanexamplebase.h"
#include <array>
#include <unordered_map>
#include <vector>

class GLTFShaderManager;
class GLTFDebugLabelHelper;
class SceneManager;

enum class GpuDrivenDrawQueue
{
	Opaque,
	Cutout,
	Transmission,
	Transparent,
};

class GpuDrivenResources
{
public:
	static constexpr uint32_t kMaxFramesInFlight = gltfviewer::kMaxFramesInFlight;

	struct FrameData
	{
		vks::Buffer instanceArrayBuffer;
		vks::Buffer mainIndirectCmdBuffer;
		vks::Buffer mainDrawCountBuffer;
		vks::Buffer shadowOpaqueIndirectCmdBuffer;
		vks::Buffer shadowOpaqueDrawCountBuffer;
		vks::Buffer shadowCutoutIndirectCmdBuffer;
		vks::Buffer shadowCutoutDrawCountBuffer;
		VkDescriptorSet graphicsDescriptorSet = VK_NULL_HANDLE;
		VkDescriptorSet computeDescriptorSetMain = VK_NULL_HANDLE;
		VkDescriptorSet computeDescriptorSetShadowOpaque = VK_NULL_HANDLE;
		VkDescriptorSet computeDescriptorSetShadowCutout = VK_NULL_HANDLE;
		uint32_t instanceCount = 0;
		uint32_t opaqueInstanceCount = 0;
		uint32_t cutoutInstanceCount = 0;
		uint32_t transmissionInstanceCount = 0;
		uint32_t transparentInstanceCount = 0;
		uint32_t shadowOpaqueInstanceOffset = 0;
		uint32_t shadowOpaqueInstanceCount = 0;
		uint32_t shadowCutoutInstanceOffset = 0;
		uint32_t shadowCutoutInstanceCount = 0;
	};


	struct PipelineCacheStats
	{
		uint32_t graphicsHit = 0;
		uint32_t graphicsMiss = 0;
		uint32_t graphicsCreate = 0;
		uint32_t graphicsLive = 0;
		uint32_t shadowCreate = 0;
	};
	struct GraphicsPipelineSet
	{
		VkPipeline solid = VK_NULL_HANDLE;
		VkPipeline wireframe = VK_NULL_HANDLE;
		VkPipeline solidLinear = VK_NULL_HANDLE;
		VkPipeline wireframeLinear = VK_NULL_HANDLE;
		VkPipeline cutout = VK_NULL_HANDLE;
		VkPipeline cutoutLinear = VK_NULL_HANDLE;
		VkPipeline transparent = VK_NULL_HANDLE;
		VkPipeline transparentLinear = VK_NULL_HANDLE;
	};

public:
	bool create(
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
		uint32_t maxTextureCount = 1024u);
	void destroy(VkDevice device, VkDescriptorPool descriptorPool);

	bool rebuildStaticResources(SceneManager& sceneManager, const std::vector<HAnimatedModel>& models);
	bool updatePerFrameResources(uint32_t frameIndex, SceneManager& sceneManager, const std::vector<HAnimatedModel>& models, const glm::mat4& viewMatrix);
	void refreshMaterialArray(SceneManager& sceneManager);

	bool isReady() const;
	bool hasDrawableInstances(uint32_t frameIndex) const;
	bool hasDrawableInstances(uint32_t frameIndex, GpuDrivenDrawQueue queue) const;
	uint32_t getInstanceCount(uint32_t frameIndex) const;
	uint32_t getQueueInstanceOffset(uint32_t frameIndex, GpuDrivenDrawQueue queue) const;
	uint32_t getQueueInstanceCount(uint32_t frameIndex, GpuDrivenDrawQueue queue) const;
	uint32_t getMainMaxDrawCount(uint32_t frameIndex) const;
	uint32_t getShadowInstanceOffset(uint32_t frameIndex, GpuDrivenDrawQueue queue) const;
	uint32_t getShadowInstanceCount(uint32_t frameIndex, GpuDrivenDrawQueue queue) const;
	uint32_t getShadowMaxDrawCount(uint32_t frameIndex, GpuDrivenDrawQueue queue) const;
	VkBuffer getMainIndirectCmdBuffer(uint32_t frameIndex) const;
	VkBuffer getMainDrawCountBuffer(uint32_t frameIndex) const;
	VkBuffer getShadowIndirectCmdBuffer(uint32_t frameIndex, GpuDrivenDrawQueue queue) const;
	VkBuffer getShadowDrawCountBuffer(uint32_t frameIndex, GpuDrivenDrawQueue queue) const;
	VkDeviceSize getIndirectCmdStride() const;

	VkDescriptorSet getGraphicsDescriptorSet(uint32_t frameIndex) const;
	VkDescriptorSet getMainComputeDescriptorSet(uint32_t frameIndex) const;
	VkDescriptorSet getShadowComputeDescriptorSet(uint32_t frameIndex, GpuDrivenDrawQueue queue) const;
	VkPipelineLayout getGraphicsPipelineLayout() const;
	bool ensureGraphicsPipelines(VkRenderPass renderPass);
	VkPipeline getGraphicsPipeline(VkRenderPass renderPass, GpuDrivenDrawQueue queue, bool wireframe, bool linearToneMap) const;
	VkPipeline getGraphicsPipeline(VkRenderPass renderPass, bool wireframe, bool linearToneMap) const;
	VkPipeline getGraphicsPipeline(bool wireframe, bool linearToneMap) const;
	VkPipeline getShadowGraphicsPipeline(GpuDrivenDrawQueue queue) const;
	VkPipelineLayout getComputePipelineLayout() const;
	VkPipeline getComputePipeline() const;

	const std::vector<PrimitiveGpu>& primitiveArrayCpu() const;

	void applyDebugLabels(const GLTFDebugLabelHelper* debugLabel) const;

	const PipelineCacheStats& getPipelineCacheStats() const { return pipelineCacheStats_; }
	void resetPipelineCacheStats() { pipelineCacheStats_ = {}; }

private:
	bool createDescriptorSetLayouts(uint32_t maxTextureCount);
	bool allocateDescriptorSets(VkDescriptorPool descriptorPool);
	bool createPipelines(
		GLTFShaderManager* shaderMgr,
		const ShaderMacros& baseMacros,
		const ConstantValue& constants,
		VkRenderPass renderPass,
		VkRenderPass shadowOpaqueRenderPass,
		VkRenderPass shadowCutoutRenderPass,
		VkPipelineCache pipelineCache,
		VkSampleCountFlagBits sampleCount,
		bool fillModeNonSolid,
		const std::array<VkDescriptorSetLayout, 3>& sharedSetLayouts);
	bool createGraphicsPipelinesForRenderPass(VkRenderPass renderPass, GraphicsPipelineSet& outPipelines);
	bool createOrResizeStaticBuffers(vks::VulkanDevice* vulkanDevice, size_t materialCount, size_t primitiveCount);
	bool createOrResizePerFrameBuffers(vks::VulkanDevice* vulkanDevice, uint32_t frameIndex, size_t totalInstanceCount, size_t mainDrawCount, size_t shadowOpaqueDrawCount, size_t shadowCutoutDrawCount);
	void destroyFrameBuffers(uint32_t frameIndex);
	void uploadMaterialArray(SceneManager& sceneManager);
	void uploadPrimitiveArray();
	void updateDescriptorSets(SceneManager& sceneManager);
	bool createFallbackTexture();
	void destroyFallbackTexture();

private:
	VkDevice device_ = VK_NULL_HANDLE;
	vks::VulkanDevice* vulkanDevice_ = nullptr;
	VkQueue copyQueue_ = VK_NULL_HANDLE;
	VkDescriptorSetLayout graphicsDescriptorSetLayout_ = VK_NULL_HANDLE;
	VkDescriptorSetLayout computeDescriptorSetLayout_ = VK_NULL_HANDLE;
	VkPipelineLayout graphicsPipelineLayout_ = VK_NULL_HANDLE;
	VkRenderPass defaultGraphicsRenderPass_ = VK_NULL_HANDLE;
	std::unordered_map<uint64_t, GraphicsPipelineSet> graphicsPipelinesByRenderPass_;
	VkPipeline shadowGraphicsPipeline_ = VK_NULL_HANDLE;
	VkPipeline shadowCutoutGraphicsPipeline_ = VK_NULL_HANDLE;
	VkPipelineLayout computePipelineLayout_ = VK_NULL_HANDLE;
	VkPipeline computePipeline_ = VK_NULL_HANDLE;

	GLTFShaderManager* shaderMgr_ = nullptr;
	ShaderMacros baseMacros_{};
	ConstantValue constants_{};
	VkPipelineCache pipelineCache_ = VK_NULL_HANDLE;
	VkSampleCountFlagBits sampleCount_ = VK_SAMPLE_COUNT_1_BIT;
	bool fillModeNonSolid_ = false;
	std::array<VkDescriptorSetLayout, 3> sharedSetLayouts_{};

	std::array<FrameData, kMaxFramesInFlight> frames_{};
	vks::Buffer materialArrayBuffer_;
	vks::Buffer primitiveArrayBuffer_;
	size_t materialCapacity_ = 0;
	size_t primitiveCapacity_ = 0;
	std::vector<PrimitiveGpu> primitiveArrayCpu_;
	std::vector<VkDescriptorImageInfo> textureSrgbImageInfos_;
	std::vector<VkDescriptorImageInfo> textureLinearImageInfos_;
	uint32_t textureDescriptorCount_ = 1;
	uint32_t maxTextureCount_ = 1024;
	vks::Texture2D fallbackTexture_;
	PipelineCacheStats pipelineCacheStats_{};
};
