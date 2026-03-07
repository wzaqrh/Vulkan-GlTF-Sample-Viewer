#include "GLTFShaderVariant.h"

#include <algorithm>
#include <sstream>

ShaderVariant::ShaderVariant() = default;

ShaderVariant::ShaderVariant(const Shader& shader, const ShaderMacros& macros)
	: shader_(shader)
	, macros_(macros)
{
}

const Shader& ShaderVariant::shader() const
{
	return shader_;
}

const ShaderMacros& ShaderVariant::macros() const
{
	return macros_;
}

ShaderMacros& ShaderVariant::macros()
{
	return macros_;
}

std::string ShaderVariant::buildKey() const
{
	ShaderVariantKey key;
	key.shaderName = shader_.name();
	key.macros = macros_;
	return key.buildKey();
}

void ShaderVariant::destroy(VkDevice device)
{
	if (module_) {
		vkDestroyShaderModule(device, module_, nullptr);
		module_ = VK_NULL_HANDLE;
	}
}

VkShaderModule ShaderVariant::module() const
{
	return module_;
}

void ShaderVariant::setModule(VkShaderModule module)
{
	module_ = module;
}

const std::string& ShaderVariant::cacheSpvPath() const
{
	return cacheSpvPath_;
}

void ShaderVariant::setCacheSpvPath(const std::string& path)
{
	cacheSpvPath_ = path;
}

std::filesystem::file_time_type ShaderVariant::sourceTime() const
{
	return sourceTime_;
}

void ShaderVariant::setSourceTime(const std::filesystem::file_time_type& time)
{
	sourceTime_ = time;
}

std::filesystem::file_time_type ShaderVariant::spvTime() const
{
	return spvTime_;
}

void ShaderVariant::setSpvTime(const std::filesystem::file_time_type& time)
{
	spvTime_ = time;
}

Shader::Shader(const std::string& name, VkShaderStageFlagBits stage)
	: name_(name)
	, stage_(stage)
{
}

const std::string& Shader::name() const
{
	return name_;
}

VkShaderStageFlagBits Shader::stage() const
{
	return stage_;
}

void ShaderMacros::clear()
{
	macros_.clear();
}

bool ShaderMacros::empty() const
{
	return macros_.empty();
}

void ShaderMacros::set(const std::string& name, int value)
{
	if (name.empty()) return;
	for (auto& m : macros_) {
		if (m.name == name) {
			m.value = value;
			return;
		}
	}
	macros_.push_back({ name, value });
}

const std::vector<ShaderMacros::Macro>& ShaderMacros::items() const
{
	return macros_;
}

std::string ShaderMacros::buildKey() const
{
	std::vector<Macro> sorted = macros_;
	sorted.erase(std::remove_if(sorted.begin(), sorted.end(), [](const Macro& m) { return m.name.empty(); }), sorted.end());
	std::sort(sorted.begin(), sorted.end(), [](const Macro& a, const Macro& b) {
		if (a.name != b.name) return a.name < b.name;
		return a.value < b.value;
	});

	std::ostringstream ss;
	for (const auto& m : sorted) {
		ss << m.name << "=" << m.value << ";";
	}
	return ss.str();
}

void ShaderMacros::buildSortedPairs(std::vector<std::string>& outPairs) const
{
	outPairs.clear();
	std::vector<Macro> sorted = macros_;
	sorted.erase(std::remove_if(sorted.begin(), sorted.end(), [](const Macro& m) { return m.name.empty(); }), sorted.end());
	std::sort(sorted.begin(), sorted.end(), [](const Macro& a, const Macro& b) {
		if (a.name != b.name) return a.name < b.name;
		return a.value < b.value;
	});
	outPairs.reserve(sorted.size());
	for (const auto& m : sorted) {
		outPairs.push_back(m.name + "=" + std::to_string(m.value));
	}
}

std::string ShaderVariantKey::buildKey() const
{
	std::ostringstream ss;
	ss << shaderName << "|" << macros.buildKey();
	return ss.str();
}

size_t ShaderVariantKey::Hash::operator()(const ShaderVariantKey& key) const
{
	size_t h = std::hash<std::string>{}(key.shaderName);
	const std::string macroKey = key.macros.buildKey();
	h ^= std::hash<std::string>{}(macroKey) + 0x9e3779b9 + (h << 6) + (h >> 2);
	return h;
}

bool ShaderVariantKey::operator==(const ShaderVariantKey& other) const
{
	return shaderName == other.shaderName && macros.buildKey() == other.macros.buildKey();
}

std::string PipelineVariantKey::buildKey() const
{
	std::ostringstream ss;
	for (int v : constants.values) {
		ss << v << ",";
	}
	ss << "|rp=" << renderPass << "|" << vertexVariant.buildKey() << "|" << fragmentVariant.buildKey();
	return ss.str();
}

size_t PipelineVariantKey::Hash::operator()(const PipelineVariantKey& key) const
{
	size_t h = ConstantValue::Hash{}(key.constants);
	h ^= std::hash<uint64_t>{}(key.renderPass) + 0x9e3779b9 + (h << 6) + (h >> 2);
	const std::string shaderKey = key.vertexVariant.buildKey() + "|" + key.fragmentVariant.buildKey();
	h ^= std::hash<std::string>{}(shaderKey) + 0x9e3779b9 + (h << 6) + (h >> 2);
	return h;
}

bool PipelineVariantKey::operator==(const PipelineVariantKey& other) const
{
	return constants == other.constants &&
		renderPass == other.renderPass &&
		vertexVariant == other.vertexVariant &&
		fragmentVariant == other.fragmentVariant;
}
