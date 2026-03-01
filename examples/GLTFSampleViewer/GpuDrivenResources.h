#pragma once
#include "GLTFConfig.h"
#include "GLTFShaderConstants.h"
#include "GLTFShaderVariant.h"
#include "GpuDrivenStructs.h"
#include "SceneResourceHandle.h"
#include "gltfShaderStruct.h"
#include "vulkanexamplebase.h"
#include <array>
#include <vector>

class GLTFShaderManager;
class GLTFDebugLabelHelper;
class SceneManager;

class GpuDrivenResources
{
public:
	static constexpr uint32_t kMaxFramesInFlight = gltfviewer::kMaxFramesInFlight;

	struct FrameData
	{
		vks::Buffer instanceArrayBuffer;
		vks::Buffer mainIndirectCmdBuffer;
		vks::Buffer mainDrawCountBuffer;
		vks::Buffer shadowIndirectCmdBuffer;
		vks::Buffer shadowDrawCountBuffer;
		VkDescriptorSet graphicsDescriptorSet = VK_NULL_HANDLE;
		VkDescriptorSet computeDescriptorSetMain = VK_NULL_HANDLE;
		VkDescriptorSet computeDescriptorSetShadow = VK_NULL_HANDLE;
		uint32_t instanceCount = 0;
	};

public:
	bool create(
		VkDevice device,
		vks::VulkanDevice* vulkanDevice,
		VkQueue copyQueue,
		VkDescriptorPool descriptorPool,
		VkRenderPass renderPass,
		VkRenderPass shadowRenderPass,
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
	bool updatePerFrameResources(uint32_t frameIndex, SceneManager& sceneManager, const std::vector<HAnimatedModel>& models);

	bool isReady() const;
	bool hasDrawableInstances(uint32_t frameIndex) const;
	uint32_t getInstanceCount(uint32_t frameIndex) const;
	uint32_t getMainMaxDrawCount(uint32_t frameIndex) const;
	uint32_t getShadowMaxDrawCount(uint32_t frameIndex) const;
	VkBuffer getMainIndirectCmdBuffer(uint32_t frameIndex) const;
	VkBuffer getMainDrawCountBuffer(uint32_t frameIndex) const;
	VkBuffer getShadowIndirectCmdBuffer(uint32_t frameIndex) const;
	VkBuffer getShadowDrawCountBuffer(uint32_t frameIndex) const;
	VkDeviceSize getIndirectCmdStride() const;

	VkDescriptorSet getGraphicsDescriptorSet(uint32_t frameIndex) const;
	VkDescriptorSet getMainComputeDescriptorSet(uint32_t frameIndex) const;
	VkDescriptorSet getShadowComputeDescriptorSet(uint32_t frameIndex) const;
	VkPipelineLayout getGraphicsPipelineLayout() const;
	VkPipeline getGraphicsPipeline(bool wireframe, bool linearToneMap) const;
	VkPipeline getShadowGraphicsPipeline() const;
	VkPipelineLayout getComputePipelineLayout() const;
	VkPipeline getComputePipeline() const;

	const std::vector<PrimitiveGpu>& primitiveArrayCpu() const;

	void applyDebugLabels(const GLTFDebugLabelHelper* debugLabel) const;

	uint32_t getMaxDrawCount(uint32_t frameIndex) const;
	VkBuffer getIndirectCmdBuffer(uint32_t frameIndex) const;
	VkBuffer getDrawCountBuffer(uint32_t frameIndex) const;
	VkDescriptorSet getComputeDescriptorSet(uint32_t frameIndex) const;

private:
	bool createDescriptorSetLayouts(uint32_t maxTextureCount);
	bool allocateDescriptorSets(VkDescriptorPool descriptorPool);
	bool createPipelines(
		GLTFShaderManager* shaderMgr,
		const ShaderMacros& baseMacros,
		const ConstantValue& constants,
		VkRenderPass renderPass,
		VkRenderPass shadowRenderPass,
		VkPipelineCache pipelineCache,
		VkSampleCountFlagBits sampleCount,
		bool fillModeNonSolid,
		const std::array<VkDescriptorSetLayout, 3>& sharedSetLayouts);
	bool createOrResizeStaticBuffers(vks::VulkanDevice* vulkanDevice, size_t materialCount, size_t primitiveCount);
	bool createOrResizePerFrameBuffers(vks::VulkanDevice* vulkanDevice, uint32_t frameIndex, size_t instanceCount);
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
	VkPipeline graphicsPipelineSolid_ = VK_NULL_HANDLE;
	VkPipeline graphicsPipelineWireframe_ = VK_NULL_HANDLE;
	VkPipeline graphicsPipelineSolidLinear_ = VK_NULL_HANDLE;
	VkPipeline graphicsPipelineWireframeLinear_ = VK_NULL_HANDLE;
	VkPipeline shadowGraphicsPipeline_ = VK_NULL_HANDLE;
	VkPipelineLayout computePipelineLayout_ = VK_NULL_HANDLE;
	VkPipeline computePipeline_ = VK_NULL_HANDLE;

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
};
