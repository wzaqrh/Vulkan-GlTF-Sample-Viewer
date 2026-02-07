#pragma once

#include "GLTFShaderConstants.h"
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

	bool isValid() const { return solid != VK_NULL_HANDLE; }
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

	std::function<VkPipelineShaderStageCreateInfo(const std::string&)> loadShader;
};

class GLTFPipelineManager
{
public:
	~GLTFPipelineManager() { destroy(); }

	bool configure(const GLTFPipelineConfig& config);
	bool ensureModelPipeline(const ConstantValue& constants);
	bool ensureSkyboxPipeline(const ConstantValue& constants);

	const GLTFPipelineSet* findModelPipeline(const ConstantValue& constants) const;
	const GLTFPipelineSet* findSkyboxPipeline(const ConstantValue& constants) const;

	void destroy();

private:
	bool createPipelineLayout(VkPipelineLayout& layout);
	bool createPipeline(const std::string& vertShader, const std::string& fragShader, const ConstantValue& constants, GLTFPipelineSet& outPipeline);
	void destroyPipelineSet(GLTFPipelineSet& pipelineSet) const;
	void clearPipelineCaches();

private:
	GLTFPipelineConfig config_{};
	VkPipelineLayout modelPipelineLayout_ = VK_NULL_HANDLE;
	VkPipelineLayout skyboxPipelineLayout_ = VK_NULL_HANDLE;

	std::unordered_map<ConstantValue, GLTFPipelineSet, ConstantValue::Hash> modelPipelines_;
	std::unordered_map<ConstantValue, GLTFPipelineSet, ConstantValue::Hash> skyboxPipelines_;
};
