#pragma once

#include "gltfShaderStruct.h"
#include <string>
#include <unordered_map>

class GLTFShaderManager
{
public:
	~GLTFShaderManager() { destroy(); }

	void configure(VkDevice device, const std::string& shaderDir);
	void destroy();

	VkPipelineShaderStageCreateInfo loadShaderStage(const std::string& shaderName);

private:
	VkShaderStageFlagBits parseStageFromName(const std::string& shaderName) const;
	std::string makeSpvPath(const std::string& shaderName) const;

private:
	VkDevice device_ = VK_NULL_HANDLE;
	std::string shaderDir_;
	std::unordered_map<std::string, VkShaderModule> shaderModuleByName_;
};

