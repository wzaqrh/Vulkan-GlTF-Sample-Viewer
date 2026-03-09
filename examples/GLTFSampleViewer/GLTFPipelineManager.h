#pragma once

#include "GLTFShaderConstants.h"
#include "GLTFShaderVariant.h"
#include "gltfShaderStruct.h"
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

struct GLTFPipelineSet
{
	VkPipelineLayout layout = VK_NULL_HANDLE;
	VkPipeline solid = VK_NULL_HANDLE;
	VkPipeline wireframe = VK_NULL_HANDLE;
	VkPipeline cutout = VK_NULL_HANDLE;
	VkPipeline transmission = VK_NULL_HANDLE;
	VkPipeline transparent = VK_NULL_HANDLE;

	bool isValid() const { return solid != VK_NULL_HANDLE; }
};


struct GLTFPipelineCacheStats
{
	uint32_t modelHit = 0;
	uint32_t modelMiss = 0;
	uint32_t modelCreate = 0;
	uint32_t modelLive = 0;
	uint32_t skyboxHit = 0;
	uint32_t skyboxMiss = 0;
	uint32_t skyboxCreate = 0;
	uint32_t skyboxLive = 0;
};
struct GLTFPipelineConfig
{
	VkDevice device = VK_NULL_HANDLE;
	VkRenderPass renderPass = VK_NULL_HANDLE;
	VkPipelineCache pipelineCache = VK_NULL_HANDLE;
	VkSampleCountFlagBits sampleCount = VK_SAMPLE_COUNT_1_BIT;
	bool fillModeNonSolid = false;

	std::array<VkDescriptorSetLayout, SET_COUNT> descriptorSetLayouts = {};
	std::vector<VkVertexInputAttributeDescription> vertexAttributes;
	uint32_t vertexStride = 0;

	std::string shaderDir;
	std::string modelVertexShader;
	std::string modelFragmentShader;
	std::string skyVertexShader;
	std::string skyFragmentShader;

	ShaderMacros modelMacros;
	ShaderMacros skyboxMacros;

	std::function<VkPipelineShaderStageCreateInfo(const std::string&, const ShaderMacros&)> loadShader;
};

class GLTFPipelineManager
{
public:
	~GLTFPipelineManager() { destroy(); }

	bool configure(const GLTFPipelineConfig& config);
	bool ensureModelPipeline(const ConstantValue& constants, const ShaderMacros& macros);
	bool ensureSkyboxPipeline(const ConstantValue& constants, const ShaderMacros& macros);

	const GLTFPipelineSet* findModelPipeline(const ConstantValue& constants, const ShaderMacros& macros) const;
	const GLTFPipelineSet* findSkyboxPipeline(const ConstantValue& constants, const ShaderMacros& macros) const;

	void destroy();
	void purgePipelinesForRenderPass(VkRenderPass renderPass);

	const GLTFPipelineCacheStats& getPipelineCacheStats() const { return cacheStats_; }
	void resetPipelineCacheStats() { cacheStats_ = {}; }

private:
	bool createPipelineLayout(VkPipelineLayout& layout);
	bool createPipeline(const std::string& vertShader, const std::string& fragShader, const ConstantValue& constants, const ShaderMacros& macros, GLTFPipelineSet& outPipeline);
	void destroyPipelineSet(GLTFPipelineSet& pipelineSet) const;
	void clearPipelineCaches();

private:
	GLTFPipelineConfig config_{};
	VkPipelineLayout modelPipelineLayout_ = VK_NULL_HANDLE;
	VkPipelineLayout skyboxPipelineLayout_ = VK_NULL_HANDLE;

	std::unordered_map<PipelineVariantKey, GLTFPipelineSet, PipelineVariantKey::Hash> modelPipelines_;
	std::unordered_map<PipelineVariantKey, GLTFPipelineSet, PipelineVariantKey::Hash> skyboxPipelines_;
	GLTFPipelineCacheStats cacheStats_{};
};
