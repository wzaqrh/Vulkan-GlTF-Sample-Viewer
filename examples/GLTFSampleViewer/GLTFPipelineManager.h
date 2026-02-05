#pragma once

#include "gltfShaderStruct.h"
#include <array>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

struct ConstantValue
{
	enum ConstantId : uint32_t {
		kTonemap = 0,
		kUseIbl,
		kUsePunctual,
		kDebug,
		kUseSkeleton,
		kCount
	};

	std::array<int, kCount> values = {
		TONEMAP_KHR_PBR_NEUTRAL,
		1,
		1,
		0,
		0
	};

	int& toneMap() { return values[kTonemap]; }
	const int& toneMap() const { return values[kTonemap]; }
	int& useIbl() { return values[kUseIbl]; }
	const int& useIbl() const { return values[kUseIbl]; }
	int& usePunctual() { return values[kUsePunctual]; }
	const int& usePunctual() const { return values[kUsePunctual]; }
	int& debugChannel() { return values[kDebug]; }
	const int& debugChannel() const { return values[kDebug]; }
	int& useSkeleton() { return values[kUseSkeleton]; }
	const int& useSkeleton() const { return values[kUseSkeleton]; }

	const int* data() const { return values.data(); }
	uint32_t byteSize() const { return static_cast<uint32_t>(values.size() * sizeof(int)); }

	ConstantValue withToneMap(int toneMapValue) const {
		ConstantValue copy = *this;
		copy.toneMap() = toneMapValue;
		return copy;
	}

	struct Hash {
		size_t operator()(const ConstantValue& cv) const {
			size_t hashValue = 0;
			for (int v : cv.values) {
				hashValue ^= std::hash<int>{}(v) + 0x9e3779b9 + (hashValue << 6) + (hashValue >> 2);
			}
			return hashValue;
		}
	};

	bool operator==(const ConstantValue& other) const { return values == other.values; }
	bool operator!=(const ConstantValue& other) const { return !(*this == other); }
	bool operator<(const ConstantValue& other) const { return values < other.values; }
};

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

	std::function<VkPipelineShaderStageCreateInfo(const std::string&, VkShaderStageFlagBits)> loadShader;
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

