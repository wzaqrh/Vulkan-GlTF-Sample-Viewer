#include "ShaderCompiler.h"

#include <shaderc/shaderc.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>
#include <filesystem>
#include <fstream>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace
{
shaderc_shader_kind toShadercKind(IBLLib::ShaderCompiler::Stage stage)
{
	if (stage == IBLLib::ShaderCompiler::Stage::Vertex) return shaderc_vertex_shader;
	if (stage == IBLLib::ShaderCompiler::Stage::TessControl) return shaderc_tess_control_shader;
	if (stage == IBLLib::ShaderCompiler::Stage::TessEvaluation) return shaderc_tess_evaluation_shader;
	if (stage == IBLLib::ShaderCompiler::Stage::Geometry) return shaderc_geometry_shader;
	if (stage == IBLLib::ShaderCompiler::Stage::Fragment) return shaderc_fragment_shader;
	if (stage == IBLLib::ShaderCompiler::Stage::Compute) return shaderc_compute_shader;
	return shaderc_glsl_infer_from_source;
}

void logCompileMessage(const char* text)
{
	if (!text || text[0] == '\0') return;
#if defined(_WIN32)
	static bool consoleReady = false;
	if (!consoleReady) {
		if (!AttachConsole(ATTACH_PARENT_PROCESS)) {
			AllocConsole();
		}
		FILE* stream = nullptr;
		freopen_s(&stream, "CONOUT$", "w", stdout);
		freopen_s(&stream, "CONOUT$", "w", stderr);
		consoleReady = true;
	}
#endif
	fprintf(stderr, "%s\n", text);
	printf("%s\n", text);
#if defined(_WIN32)
	OutputDebugStringA(text);
	OutputDebugStringA("\n");
#endif
}

bool tryPromoteEntryToMain(std::string& source, const char* entryPoint)
{
	if (!entryPoint || entryPoint[0] == '\0') return false;
	const std::string entryName(entryPoint);
	const std::string token = "void " + entryName + "(";
	const size_t pos = source.find(token);
	if (pos == std::string::npos) return false;
	source.replace(pos, token.size(), "void main(");
	return true;
}

void dumpFailedShaderSource(const std::string& source, IBLLib::ShaderCompiler::Stage stage, const char* requestedEntry)
{
	try {
		const std::filesystem::path dir = std::filesystem::current_path() / "cache" / "ibl";
		std::filesystem::create_directories(dir);
		const std::string entry = (requestedEntry && requestedEntry[0] != '\0') ? requestedEntry : "main";
		const std::filesystem::path file = dir / ("last_failed_ibl_shader_stage" + std::to_string(static_cast<int>(stage)) + "_" + entry + ".glsl");
		std::ofstream out(file, std::ios::binary | std::ios::trunc);
		if (out.is_open()) {
			out.write(source.data(), static_cast<std::streamsize>(source.size()));
			out.close();
			logCompileMessage((std::string("IBLSampler failed shader source dumped to: ") + file.generic_string()).c_str());
		}
	}
	catch (...) {
		logCompileMessage("IBLSampler failed to dump shader source");
	}
}
}

bool IBLLib::ShaderCompiler::compile(const std::string& _glslBlob, const char* _entryPoint, Stage _stage, std::vector<uint32_t>& _outSpvBlob)
{
	_outSpvBlob.clear();
	if (_glslBlob.empty()) return false;

	const char* entryPoint = (_entryPoint && _entryPoint[0] != '\0') ? _entryPoint : "main";
	std::string compileSource = _glslBlob;
	const char* compileEntryPoint = entryPoint;

	if (strcmp(entryPoint, "main") != 0) {
		if (!tryPromoteEntryToMain(compileSource, entryPoint)) {
			// 兜底：当无法定位函数定义时，再用包装函数方式构造 main。
			compileSource += std::string("\nvoid main(){ ") + entryPoint + "(); }\n";
		}
		compileEntryPoint = "main";
	}

	shaderc_compiler_t compiler = shaderc_compiler_initialize();
	shaderc_compile_options_t options = shaderc_compile_options_initialize();
	if (compiler == nullptr || options == nullptr) {
		if (options) shaderc_compile_options_release(options);
		if (compiler) shaderc_compiler_release(compiler);
		logCompileMessage("IBLSampler shaderc init failed");
		return false;
	}

	shaderc_compile_options_set_target_env(options, shaderc_target_env_vulkan, shaderc_env_version_vulkan_1_0);
	shaderc_compile_options_set_optimization_level(options, shaderc_optimization_level_performance);

	const shaderc_shader_kind kind = toShadercKind(_stage);
	shaderc_compilation_result_t result = shaderc_compile_into_spv(
		compiler,
		compileSource.data(),
		compileSource.size(),
		kind,
		"IBLSamplerInlineShader",
		compileEntryPoint,
		options);

	const auto status = shaderc_result_get_compilation_status(result);
	if (status != shaderc_compilation_status_success) {
		const char* err = shaderc_result_get_error_message(result);
		dumpFailedShaderSource(compileSource, _stage, entryPoint);
		if (err && err[0] != '\0') {
			std::string msg = std::string("IBLSampler shader compile failed, stage=")
				+ std::to_string(static_cast<int>(_stage))
				+ ", requestedEntry=" + entryPoint
				+ ", compileEntry=" + compileEntryPoint
				+ "\n"
				+ err;
			logCompileMessage(msg.c_str());
		}
		else {
			logCompileMessage("IBLSampler shader compile failed with empty error text");
		}
		shaderc_result_release(result);
		shaderc_compile_options_release(options);
		shaderc_compiler_release(compiler);
		return false;
	}

	const size_t spvSize = shaderc_result_get_length(result);
	const char* spvBytes = shaderc_result_get_bytes(result);
	if (spvSize == 0 || spvBytes == nullptr || (spvSize % sizeof(uint32_t)) != 0) {
		logCompileMessage("IBLSampler shader compile produced invalid SPIR-V blob");
		shaderc_result_release(result);
		shaderc_compile_options_release(options);
		shaderc_compiler_release(compiler);
		return false;
	}

	_outSpvBlob.resize(spvSize / sizeof(uint32_t));
	memcpy(_outSpvBlob.data(), spvBytes, spvSize);

	shaderc_result_release(result);
	shaderc_compile_options_release(options);
	shaderc_compiler_release(compiler);
	return true;
}

IBLLib::ShaderCompiler::ShaderCompiler()
{
}

IBLLib::ShaderCompiler::~ShaderCompiler()
{
}
