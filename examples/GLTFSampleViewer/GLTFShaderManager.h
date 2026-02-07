#pragma once

#include "gltfShaderStruct.h"
#include <array>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

class GLTFShaderManager
{
public:
	struct ShaderMacro {
		std::string name;
		int value = 0;
	};
	using ShaderMacroList = std::vector<ShaderMacro>;

	~GLTFShaderManager() { destroy(); }

	void configure(VkDevice device, const std::string& shaderDir);
	void destroy();

	VkPipelineShaderStageCreateInfo loadShaderStage(const std::string& shaderName);
	VkPipelineShaderStageCreateInfo loadShaderStage(const std::string& shaderName, const ShaderMacroList& macros);
	std::array<VkPipelineShaderStageCreateInfo, 2> loadShaderStages(const std::string& vertexShaderName, const std::string& fragmentShaderName);
	std::array<VkPipelineShaderStageCreateInfo, 2> loadShaderStages(const std::string& vertexShaderName, const std::string& fragmentShaderName, const ShaderMacroList& macros);

private:
	struct ShaderRecord {
		VkShaderModule module = VK_NULL_HANDLE;
		std::filesystem::file_time_type sourceTime{};
		std::filesystem::file_time_type spvTime{};
		std::string cacheSpvPath;
	};

	ShaderRecord& loadOrReloadShader(const std::string& shaderName, const ShaderMacroList& macros);
	std::string buildCacheSpvPath(const std::string& shaderName, const ShaderMacroList& macros) const;
	std::string shortenCacheName(const std::string& shaderName, const ShaderMacroList& macros) const;
	std::string buildMacroKey(const ShaderMacroList& macros) const;
	std::string calcMD5Hex(const std::string& text) const;
	std::filesystem::file_time_type getNewestDependencyTime(const std::filesystem::path& sourcePath) const;
	void collectDependenciesRecursive(const std::filesystem::path& sourcePath, std::unordered_map<std::string, bool>& visited, std::filesystem::file_time_type& newestTime) const;
	bool compileToSpv(const std::filesystem::path& sourcePath, const std::filesystem::path& outSpvPath, const ShaderMacroList& macros) const;

	VkShaderStageFlagBits parseStageFromName(const std::string& shaderName) const;
	std::filesystem::path makeSourcePath(const std::string& shaderName) const;

private:
	VkDevice device_ = VK_NULL_HANDLE;
	std::filesystem::path shaderDir_;
	std::filesystem::path cacheDir_;
	std::unordered_map<std::string, ShaderRecord> shaderByName_;
};
