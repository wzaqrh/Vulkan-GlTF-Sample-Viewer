#pragma once

#include "GLTFShaderVariant.h"
#include <array>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

class GLTFShaderManager
{
public:
	~GLTFShaderManager() { destroy(); }

	void configure(VkDevice device, const std::string& shaderDir);
	void destroy();

	VkPipelineShaderStageCreateInfo loadShaderStage(const std::string& shaderName);
	VkPipelineShaderStageCreateInfo loadShaderStage(const std::string& shaderName, const ShaderMacros& macros);
	std::array<VkPipelineShaderStageCreateInfo, 2> loadShaderStages(const std::string& vertexShaderName, const std::string& fragmentShaderName);
	std::array<VkPipelineShaderStageCreateInfo, 2> loadShaderStages(const std::string& vertexShaderName, const std::string& fragmentShaderName, const ShaderMacros& macros);

private:
	ShaderVariant& loadOrReloadShader(const std::string& shaderName, const ShaderMacros& macros);
	Shader& getOrCreateShader(const std::string& shaderName);
	std::string buildCacheSpvPath(const std::string& shaderName, const ShaderMacros& macros) const;
	std::string shortenCacheName(const std::string& shaderName, const ShaderMacros& macros) const;
	std::string buildModuleDebugName(const std::string& shaderName, const ShaderMacros& macros) const;
	std::string buildMacroKey(const ShaderMacros& macros) const;
	void appendVariantRecord(const std::string& spvPath, const std::string& shaderName, const ShaderMacros& macros) const;
	std::string calcMD5Hex(const std::string& text) const;
	std::filesystem::file_time_type getNewestDependencyTime(const std::filesystem::path& sourcePath) const;
	void collectDependenciesRecursive(const std::filesystem::path& sourcePath, std::unordered_map<std::string, bool>& visited, std::filesystem::file_time_type& newestTime) const;
	bool compileToSpv(const std::filesystem::path& sourcePath, const std::filesystem::path& outSpvPath, const ShaderMacros& macros) const;

	VkShaderStageFlagBits parseStageFromName(const std::string& shaderName) const;
	std::filesystem::path makeSourcePath(const std::string& shaderName) const;

private:
	VkDevice device_ = VK_NULL_HANDLE;
	std::filesystem::path shaderDir_;
	std::filesystem::path cacheDir_;
	std::unordered_map<std::string, Shader> shadersByName_;
	std::unordered_map<ShaderVariantKey, ShaderVariant, ShaderVariantKey::Hash> shaderVariants_;
};
