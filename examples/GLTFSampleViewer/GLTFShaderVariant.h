#pragma once

#include "GLTFShaderConstants.h"
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

class ShaderMacros
{
public:
	struct Macro {
		std::string name;
		int value = 0;
	};

	void clear();
	bool empty() const;
	void set(const std::string& name, int value);
	const std::vector<Macro>& items() const;

	std::string buildKey() const;
	void buildSortedPairs(std::vector<std::string>& outPairs) const;

private:
	std::vector<Macro> macros_;
};

class Shader
{
public:
	Shader() = default;
	explicit Shader(const std::string& name, VkShaderStageFlagBits stage);

	const std::string& name() const;
	VkShaderStageFlagBits stage() const;

private:
	std::string name_;
	VkShaderStageFlagBits stage_ = static_cast<VkShaderStageFlagBits>(0);
};

struct ShaderVariantKey
{
	std::string shaderName;
	ShaderMacros macros;

	std::string buildKey() const;

	struct Hash {
		size_t operator()(const ShaderVariantKey& key) const;
	};

	bool operator==(const ShaderVariantKey& other) const;
};

class ShaderVariant
{
public:
	ShaderVariant();
	ShaderVariant(const Shader& shader, const ShaderMacros& macros);

	const Shader& shader() const;

	const ShaderMacros& macros() const;
	ShaderMacros& macros();

	std::string buildKey() const;

	void destroy(VkDevice device);

	VkShaderModule module() const;
	void setModule(VkShaderModule module);

	const std::string& cacheSpvPath() const;
	void setCacheSpvPath(const std::string& path);

	std::filesystem::file_time_type sourceTime() const;
	void setSourceTime(const std::filesystem::file_time_type& time);

	std::filesystem::file_time_type spvTime() const;
	void setSpvTime(const std::filesystem::file_time_type& time);

private:
	Shader shader_{};
	ShaderMacros macros_{};
	VkShaderModule module_ = VK_NULL_HANDLE;
	std::filesystem::file_time_type sourceTime_{};
	std::filesystem::file_time_type spvTime_{};
	std::string cacheSpvPath_;
};

struct PipelineVariantKey
{
	ConstantValue constants;
	uint64_t renderPass = 0;
	ShaderVariantKey vertexVariant;
	ShaderVariantKey fragmentVariant;

	std::string buildKey() const;

	struct Hash {
		size_t operator()(const PipelineVariantKey& key) const;
	};

	bool operator==(const PipelineVariantKey& other) const;
};
