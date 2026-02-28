#include "GLTFShaderManager.h"

#include "VulkanDebug.h"
#include "md5.h"
#include <cassert>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <shaderc/shaderc.h>

namespace {
struct ShadercIncludeContext {
	std::filesystem::path shaderRoot;
};

static std::string readTextFile(const std::filesystem::path& path)
{
	std::ifstream in(path, std::ios::binary);
	if (!in.is_open()) return {};
	std::ostringstream ss;
	ss << in.rdbuf();
	return ss.str();
}

static shaderc_include_result* shadercIncludeResolve(void* user_data, const char* requested_source, int type, const char* requesting_source, size_t)
{
	auto* ctx = reinterpret_cast<ShadercIncludeContext*>(user_data);
	auto* result = new shaderc_include_result{};

	std::filesystem::path resolved;
	if (type == shaderc_include_type_relative && requesting_source && requesting_source[0]) {
		std::filesystem::path reqPath(requesting_source);
		resolved = reqPath.parent_path() / requested_source;
		if (!std::filesystem::exists(resolved)) {
			resolved = ctx->shaderRoot / requested_source;
		}
	}
	else {
		resolved = ctx->shaderRoot / requested_source;
	}

	std::string content = readTextFile(resolved);
	if (content.empty()) {
		const std::string err = std::string("cannot resolve include: ") + requested_source;
		char* errBuf = static_cast<char*>(malloc(err.size() + 1));
		memcpy(errBuf, err.c_str(), err.size() + 1);
		char* emptySourceName = static_cast<char*>(malloc(1));
		emptySourceName[0] = '\0';
		result->content = errBuf;
		result->content_length = err.size();
		result->source_name = emptySourceName;
		result->source_name_length = 0;
		return result;
	}

	const std::string resolvedStr = resolved.string();
	char* sourceName = static_cast<char*>(malloc(resolvedStr.size() + 1));
	memcpy(sourceName, resolvedStr.c_str(), resolvedStr.size() + 1);
	char* sourceContent = static_cast<char*>(malloc(content.size() + 1));
	memcpy(sourceContent, content.c_str(), content.size() + 1);

	result->source_name = sourceName;
	result->source_name_length = resolvedStr.size();
	result->content = sourceContent;
	result->content_length = content.size();
	return result;
}

static void shadercIncludeRelease(void*, shaderc_include_result* include_result)
{
	if (!include_result) return;
	free((void*)include_result->source_name);
	free((void*)include_result->content);
	delete include_result;
}
} // namespace

void GLTFShaderManager::configure(VkDevice device, const std::string& shaderDir)
{
	if (device_ != device) {
		destroy();
	}
	device_ = device;
	shaderDir_ = std::filesystem::path(shaderDir);
	cacheDir_ = std::filesystem::current_path() / "cache" / "shaders";
	std::filesystem::create_directories(cacheDir_);
}

void GLTFShaderManager::destroy()
{
	for (auto& it : shaderVariants_) {
		it.second.destroy(device_);
	}
	shaderVariants_.clear();
	shadersByName_.clear();
}

VkPipelineShaderStageCreateInfo GLTFShaderManager::loadShaderStage(const std::string& shaderName)
{
	ShaderMacros emptyMacros;
	return loadShaderStage(shaderName, emptyMacros);
}

VkPipelineShaderStageCreateInfo GLTFShaderManager::loadShaderStage(const std::string& shaderName, const ShaderMacros& macros)
{
	auto stage = parseStageFromName(shaderName);
	assert(stage != static_cast<VkShaderStageFlagBits>(0));

	auto& rec = loadOrReloadShader(shaderName, macros);
	assert(rec.module());

	VkPipelineShaderStageCreateInfo shaderStage = {};
	shaderStage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	shaderStage.stage = stage;
	shaderStage.module = rec.module();
	shaderStage.pName = "main";
	return shaderStage;
}

std::array<VkPipelineShaderStageCreateInfo, 2> GLTFShaderManager::loadShaderStages(const std::string& vertexShaderName, const std::string& fragmentShaderName)
{
	return {
		loadShaderStage(vertexShaderName),
		loadShaderStage(fragmentShaderName)
	};
}

std::array<VkPipelineShaderStageCreateInfo, 2> GLTFShaderManager::loadShaderStages(const std::string& vertexShaderName, const std::string& fragmentShaderName, const ShaderMacros& macros)
{
	return {
		loadShaderStage(vertexShaderName, macros),
		loadShaderStage(fragmentShaderName, macros)
	};
}

ShaderVariant& GLTFShaderManager::loadOrReloadShader(const std::string& shaderName, const ShaderMacros& macros)
{
	Shader& shader = getOrCreateShader(shaderName);
	const std::string macroKey = buildMacroKey(macros);
	const std::string variantName = shortenCacheName(shaderName, macros);
	ShaderVariantKey key;
	key.shaderName = shaderName;
	key.macros = macros;
	auto it = shaderVariants_.find(key);
	if (it == shaderVariants_.end()) {
		auto res = shaderVariants_.emplace(key, ShaderVariant(shader, macros));
		it = res.first;
	}
	auto& rec = it->second;
	const std::filesystem::path sourcePath = makeSourcePath(shaderName);
	const std::filesystem::path cacheSpvPath = buildCacheSpvPath(shaderName, macros);
	const std::filesystem::path localSpvPath = sourcePath.parent_path() / (shortenCacheName(shaderName, macros) + ".spv");

	const bool sourceExists = std::filesystem::exists(sourcePath);
	const std::filesystem::file_time_type sourceTime = sourceExists ? getNewestDependencyTime(sourcePath) : std::filesystem::file_time_type::min();

	const bool localSpvExists = std::filesystem::exists(localSpvPath);
	const std::filesystem::file_time_type localSpvTime = localSpvExists ? std::filesystem::last_write_time(localSpvPath) : std::filesystem::file_time_type::min();
	
	bool cacheSpvExists = std::filesystem::exists(cacheSpvPath);
	std::filesystem::file_time_type cacheSpvTime = cacheSpvExists ? std::filesystem::last_write_time(cacheSpvPath) : std::filesystem::file_time_type::min();
	if (bool sourceIsNewest = sourceExists && (sourceTime >= localSpvTime) && (sourceTime >= cacheSpvTime)) {
		std::cout
			<< "[ShaderManager] compile variant=" << variantName
			<< " shader=" << shaderName
			<< " macros={" << (macroKey.empty() ? "none" : macroKey) << "}"
			<< " source=" << sourcePath.string()
			<< " output=" << cacheSpvPath.string()
			<< std::endl;
		if (!compileToSpv(sourcePath, cacheSpvPath, macros)) {
			std::cout
				<< "[ShaderManager] compile failed variant=" << variantName
				<< " shader=" << shaderName
				<< " macros={" << (macroKey.empty() ? "none" : macroKey) << "}"
				<< " source=" << sourcePath.string()
				<< std::endl;
			rec.destroy(device_);
			rec.setCacheSpvPath({});
			rec.setSpvTime(std::filesystem::file_time_type::min());
			rec.setSourceTime(sourceTime);
			return rec;
		}
		cacheSpvExists = std::filesystem::exists(cacheSpvPath);
		cacheSpvTime = cacheSpvExists ? std::filesystem::last_write_time(cacheSpvPath) : std::filesystem::file_time_type::min();
	}

	std::filesystem::path selectedSpvPath;
	std::filesystem::file_time_type selectedSpvTime = std::filesystem::file_time_type::min();
	if (localSpvExists && (localSpvTime >= cacheSpvTime && localSpvTime >= sourceTime)) {
		selectedSpvPath = localSpvPath;
		selectedSpvTime = localSpvTime;
	}
	else if (cacheSpvExists && cacheSpvTime >= sourceTime) {
		selectedSpvPath = cacheSpvPath;
		selectedSpvTime = cacheSpvTime;
	}
	if (selectedSpvPath.empty()) {
		std::cout
			<< "[ShaderManager] no_spv variant=" << variantName
			<< " shader=" << shaderName
			<< " macros={" << (macroKey.empty() ? "none" : macroKey) << "}"
			<< " local=" << localSpvPath.string()
			<< " cache=" << cacheSpvPath.string()
			<< std::endl;
		return rec;
	}
	std::cout
		<< "[ShaderManager] load variant=" << variantName
		<< " shader=" << shaderName
		<< " macros={" << (macroKey.empty() ? "none" : macroKey) << "}"
		<< " selected=" << selectedSpvPath.string()
		<< " sourceNewest=" << (sourceExists && (sourceTime >= localSpvTime) && (sourceTime >= cacheSpvTime) ? "true" : "false")
		<< std::endl;

	const bool needReloadModule = (rec.module() == VK_NULL_HANDLE) || (rec.cacheSpvPath() != selectedSpvPath.string()) || (rec.spvTime() < selectedSpvTime);
	if (needReloadModule) {
		rec.destroy(device_);
		const VkShaderModule module = vks::tools::loadShader(selectedSpvPath.string().c_str(), device_);
		rec.setModule(module);
		if (module == VK_NULL_HANDLE) {
			std::cout
				<< "[ShaderManager] module_load_failed variant=" << variantName
				<< " shader=" << shaderName
				<< " macros={" << (macroKey.empty() ? "none" : macroKey) << "}"
				<< " selected=" << selectedSpvPath.string()
				<< std::endl;
			return rec;
		}
		vks::debugutils::setDebugName(device_, reinterpret_cast<uint64_t>(module), VK_OBJECT_TYPE_SHADER_MODULE, buildModuleDebugName(shaderName, macros));
		rec.setCacheSpvPath(selectedSpvPath.string());
		rec.setSpvTime(selectedSpvTime);
		appendVariantRecord(selectedSpvPath.string(), shaderName, macros);
	}
	rec.setSourceTime(sourceTime);
	return rec;
}

Shader& GLTFShaderManager::getOrCreateShader(const std::string& shaderName)
{
	auto it = shadersByName_.find(shaderName);
	if (it != shadersByName_.end()) return it->second;

	auto stage = parseStageFromName(shaderName);
	auto res = shadersByName_.emplace(shaderName, Shader(shaderName, stage));
	return res.first->second;
}

std::string GLTFShaderManager::buildCacheSpvPath(const std::string& shaderName, const ShaderMacros& macros) const
{
	return (cacheDir_ / (shortenCacheName(shaderName, macros) + ".spv")).string();
}

std::string GLTFShaderManager::shortenCacheName(const std::string& shaderName, const ShaderMacros& macros) const
{
	if (macros.empty()) return shaderName;

	std::vector<std::string> pairs;
	macros.buildSortedPairs(pairs);
	if (pairs.empty()) return shaderName;

	std::string suffix;
	if (pairs.size() >= 3) suffix = calcMD5Hex(shaderName + "|" + buildMacroKey(macros));
	else {
		for (size_t i = 0; i < pairs.size(); ++i) {
			if (i > 0) suffix += "_";
			suffix += pairs[i];
		}
	}
	if (suffix.empty()) return shaderName;
	return shaderName + "__" + suffix;
}

std::string GLTFShaderManager::buildModuleDebugName(const std::string& shaderName, const ShaderMacros& macros) const
{
	return "ShaderModule." + shortenCacheName(shaderName, macros);
}

std::string GLTFShaderManager::buildMacroKey(const ShaderMacros& macros) const
{
	return macros.buildKey();
}

void GLTFShaderManager::appendVariantRecord(const std::string& spvPath, const std::string& shaderName, const ShaderMacros& macros) const
{
	const std::filesystem::path recordPath = cacheDir_ / "variants.txt";
	std::ofstream out(recordPath, std::ios::app);
	if (!out.is_open()) return;
	out << spvPath << " | " << shaderName << " | " << buildMacroKey(macros) << "\n";
}

std::string GLTFShaderManager::calcMD5Hex(const std::string& text) const
{
	MD5Context ctx{};
	md5Init(&ctx);
	std::string mutableText = text;
	md5Update(&ctx, reinterpret_cast<uint8_t*>(mutableText.data()), mutableText.size());
	md5Finalize(&ctx);

	static const char* hex = "0123456789abcdef";
	std::string out;
	out.resize(32);
	for (int i = 0; i < 16; ++i) {
		out[i * 2] = hex[(ctx.digest[i] >> 4) & 0x0F];
		out[i * 2 + 1] = hex[(ctx.digest[i]) & 0x0F];
	}
	return out;
}

std::filesystem::file_time_type GLTFShaderManager::getNewestDependencyTime(const std::filesystem::path& sourcePath) const
{
	std::unordered_map<std::string, bool> visited;
	std::filesystem::file_time_type newest = std::filesystem::file_time_type::min();
	collectDependenciesRecursive(sourcePath, visited, newest);
	return newest;
}

void GLTFShaderManager::collectDependenciesRecursive(const std::filesystem::path& sourcePath, std::unordered_map<std::string, bool>& visited, std::filesystem::file_time_type& newestTime) const
{
	const auto norm = sourcePath.lexically_normal().string();
	if (visited[norm]) return;
	visited[norm] = true;

	if (!std::filesystem::exists(sourcePath)) return;
	auto t = std::filesystem::last_write_time(sourcePath);
	if (t > newestTime) newestTime = t;

	std::ifstream in(sourcePath);
	if (!in.is_open()) return;
	std::string line;
	while (std::getline(in, line)) {
		auto pos = line.find("#include");
		if (pos == std::string::npos) continue;
		auto q0 = line.find('"', pos);
		if (q0 == std::string::npos) continue;
		auto q1 = line.find('"', q0 + 1);
		if (q1 == std::string::npos) continue;
		std::string includeName = line.substr(q0 + 1, q1 - q0 - 1);
		auto includePath = sourcePath.parent_path() / includeName;
		if (!std::filesystem::exists(includePath)) {
			includePath = shaderDir_ / includeName;
		}
		collectDependenciesRecursive(includePath, visited, newestTime);
	}
}

bool GLTFShaderManager::compileToSpv(const std::filesystem::path& sourcePath, const std::filesystem::path& outSpvPath, const ShaderMacros& macros) const
{
	const std::string sourceText = readTextFile(sourcePath);
	if (sourceText.empty()) return false;

	auto stage = parseStageFromName(sourcePath.filename().string());
	if (stage == static_cast<VkShaderStageFlagBits>(0)) return false;

	shaderc_shader_kind kind = shaderc_glsl_infer_from_source;
	if (stage == VK_SHADER_STAGE_VERTEX_BIT) kind = shaderc_vertex_shader;
	else if (stage == VK_SHADER_STAGE_FRAGMENT_BIT) kind = shaderc_fragment_shader;
	else if (stage == VK_SHADER_STAGE_COMPUTE_BIT) kind = shaderc_compute_shader;

	shaderc_compiler_t compiler = shaderc_compiler_initialize();
	shaderc_compile_options_t options = shaderc_compile_options_initialize();
	if (!compiler || !options) {
		if (options) shaderc_compile_options_release(options);
		if (compiler) shaderc_compiler_release(compiler);
		return false;
	}
	ShadercIncludeContext includeCtx{ shaderDir_ };
	shaderc_compile_options_set_include_callbacks(options, shadercIncludeResolve, shadercIncludeRelease, &includeCtx);
	shaderc_compile_options_set_target_env(options, shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_0);
	shaderc_compile_options_set_optimization_level(options, shaderc_optimization_level_performance);
	for (const auto& m : macros.items()) {
		if (m.name.empty()) continue;
		const std::string val = std::to_string(m.value);
		shaderc_compile_options_add_macro_definition(options, m.name.c_str(), m.name.size(), val.c_str(), val.size());
	}

	shaderc_compilation_result_t result = shaderc_compile_into_spv(
		compiler,
		sourceText.c_str(),
		sourceText.size(),
		kind,
		sourcePath.string().c_str(),
		"main",
		options
	);

	const auto status = shaderc_result_get_compilation_status(result);
	if (status != shaderc_compilation_status_success) {
		const char* err = shaderc_result_get_error_message(result);
		if (err && err[0]) {
			std::cout << "shaderc compile failed: " << sourcePath.string() << "\n" << err << std::endl;
		}
		shaderc_result_release(result);
		shaderc_compile_options_release(options);
		shaderc_compiler_release(compiler);
		return false;
	}

	std::filesystem::create_directories(outSpvPath.parent_path());
	std::ofstream out(outSpvPath, std::ios::binary | std::ios::trunc);
	out.write(shaderc_result_get_bytes(result), shaderc_result_get_length(result));
	out.close();

	shaderc_result_release(result);
	shaderc_compile_options_release(options);
	shaderc_compiler_release(compiler);
	return out.good();
}

VkShaderStageFlagBits GLTFShaderManager::parseStageFromName(const std::string& shaderName) const
{
	if (shaderName.size() >= 5 && shaderName.substr(shaderName.size() - 5) == ".vert") return VK_SHADER_STAGE_VERTEX_BIT;
	if (shaderName.size() >= 5 && shaderName.substr(shaderName.size() - 5) == ".frag") return VK_SHADER_STAGE_FRAGMENT_BIT;
	if (shaderName.size() >= 5 && shaderName.substr(shaderName.size() - 5) == ".comp") return VK_SHADER_STAGE_COMPUTE_BIT;
	return static_cast<VkShaderStageFlagBits>(0);
}

std::filesystem::path GLTFShaderManager::makeSourcePath(const std::string& shaderName) const
{
	return shaderDir_ / shaderName;
}
