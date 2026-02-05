#include "GLTFShaderManager.h"

#include <cassert>

void GLTFShaderManager::configure(VkDevice device, const std::string& shaderDir)
{
	if (device_ != device) {
		destroy();
	}
	device_ = device;
	shaderDir_ = shaderDir;
}

void GLTFShaderManager::destroy()
{
	for (auto& it : shaderModuleByName_) {
		if (it.second) {
			vkDestroyShaderModule(device_, it.second, nullptr);
			it.second = VK_NULL_HANDLE;
		}
	}
	shaderModuleByName_.clear();
}

VkPipelineShaderStageCreateInfo GLTFShaderManager::loadShaderStage(const std::string& shaderName)
{
	assert(device_ != VK_NULL_HANDLE);
	auto stage = parseStageFromName(shaderName);
	assert(stage != static_cast<VkShaderStageFlagBits>(0));

	auto it = shaderModuleByName_.find(shaderName);
	if (it == shaderModuleByName_.end()) {
		const auto path = makeSpvPath(shaderName);
		VkShaderModule module = vks::tools::loadShader(path.c_str(), device_);
		assert(module != VK_NULL_HANDLE);
		it = shaderModuleByName_.emplace(shaderName, module).first;
	}

	VkPipelineShaderStageCreateInfo shaderStage = {};
	shaderStage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	shaderStage.stage = stage;
	shaderStage.module = it->second;
	shaderStage.pName = "main";
	return shaderStage;
}

VkShaderStageFlagBits GLTFShaderManager::parseStageFromName(const std::string& shaderName) const
{
	if (shaderName.size() >= 5 && shaderName.substr(shaderName.size() - 5) == ".vert") return VK_SHADER_STAGE_VERTEX_BIT;
	if (shaderName.size() >= 5 && shaderName.substr(shaderName.size() - 5) == ".frag") return VK_SHADER_STAGE_FRAGMENT_BIT;
	if (shaderName.size() >= 5 && shaderName.substr(shaderName.size() - 5) == ".comp") return VK_SHADER_STAGE_COMPUTE_BIT;
	return static_cast<VkShaderStageFlagBits>(0);
}

std::string GLTFShaderManager::makeSpvPath(const std::string& shaderName) const
{
	return shaderDir_ + shaderName + ".spv";
}
