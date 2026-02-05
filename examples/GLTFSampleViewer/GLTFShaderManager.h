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
	~GLTFShaderManager() { destroy(); }

	void configure(VkDevice device, const std::string& shaderDir);
	void destroy();

	VkPipelineShaderStageCreateInfo loadShaderStage(const std::string& shaderName);
	std::array<VkPipelineShaderStageCreateInfo, 2> loadShaderStages(const std::string& vertexShaderName, const std::string& fragmentShaderName);

private:
	struct ShaderRecord {
		VkShaderModule module = VK_NULL_HANDLE;
		std::filesystem::file_time_type sourceTime{};
		std::filesystem::file_time_type spvTime{};
		std::string cacheSpvPath;
	};

	ShaderRecord& loadOrReloadShader(const std::string& shaderName);
	std::string buildCacheSpvPath(const std::string& shaderName) const;
	std::string shortenCacheName(const std::string& shaderName) const;
	std::string calcMD5Hex(const std::string& text) const;
	std::filesystem::file_time_type getNewestDependencyTime(const std::filesystem::path& sourcePath) const;
	void collectDependenciesRecursive(const std::filesystem::path& sourcePath, std::unordered_map<std::string, bool>& visited, std::filesystem::file_time_type& newestTime) const;
	bool compileToSpv(const std::filesystem::path& sourcePath, const std::filesystem::path& outSpvPath) const;

	VkShaderStageFlagBits parseStageFromName(const std::string& shaderName) const;
	std::string makeSourcePath(const std::string& shaderName) const;

private:
	VkDevice device_ = VK_NULL_HANDLE;
	std::string shaderDir_;
	std::filesystem::path cacheDir_;
	std::unordered_map<std::string, ShaderRecord> shaderByName_;
};
