#include "EnvironmentIblBaker.h"
#include "GltfIblSampler.h"
#include "stb_image.h"
#include <array>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>
#if defined(_WIN32)
#include <windows.h>
#endif

namespace
{
std::string bakeStateToText(EnvironmentIblBakeState state)
{
	if (state == EnvironmentIblBakeState::Idle) return "Idle";
	if (state == EnvironmentIblBakeState::Hashing) return "Hashing";
	if (state == EnvironmentIblBakeState::Baking) return "Baking";
	if (state == EnvironmentIblBakeState::CacheHit) return "CacheHit";
	if (state == EnvironmentIblBakeState::Done) return "Done";
	if (state == EnvironmentIblBakeState::Failed) return "Failed";
	return "Unknown";
}

void logBakerMessage(const std::string& message)
{
	if (message.empty()) return;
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
	fprintf(stderr, "%s\n", message.c_str());
	printf("%s\n", message.c_str());
#if defined(_WIN32)
	OutputDebugStringA(message.c_str());
	OutputDebugStringA("\n");
#endif
}

const char* iblResultToText(IBLLib::Result result)
{
	if (result == IBLLib::Success) return "Success";
	if (result == IBLLib::VulkanInitializationFailed) return "VulkanInitializationFailed";
	if (result == IBLLib::VulkanError) return "VulkanError";
	if (result == IBLLib::InputPanoramaFileNotFound) return "InputPanoramaFileNotFound";
	if (result == IBLLib::ShaderFileNotFound) return "ShaderFileNotFound";
	if (result == IBLLib::ShaderCompilationFailed) return "ShaderCompilationFailed";
	if (result == IBLLib::FileNotFound) return "FileNotFound";
	if (result == IBLLib::InvalidArgument) return "InvalidArgument";
	if (result == IBLLib::KtxError) return "KtxError";
	if (result == IBLLib::StbError) return "StbError";
	return "Unknown";
}

std::string toHex(uint64_t value)
{
	std::ostringstream oss;
	oss << std::hex;
	oss.width(16);
	oss.fill('0');
	oss << value;
	return oss.str();
}

uint64_t fnv1aAppend(uint64_t hash, const void* data, size_t size)
{
	static constexpr uint64_t kFnvPrime = 1099511628211ull;
	auto* bytes = reinterpret_cast<const uint8_t*>(data);
	for (size_t i = 0; i < size; ++i) {
		hash ^= uint64_t(bytes[i]);
		hash *= kFnvPrime;
	}
	return hash;
}

bool isBakeOutputReady(const std::filesystem::path& outputDir)
{
	const std::array<std::filesystem::path, 4> requiredFiles = {
		outputDir / "source" / "cubemap.ktx2",
		outputDir / "lambertian" / "diffuse.ktx2",
		outputDir / "ggx" / "specular.ktx2",
		outputDir / "charlie" / "sheen.ktx2"
	};
	for (const auto& filePath : requiredFiles) {
		if (!std::filesystem::exists(filePath)) return false;
		std::error_code ec;
		const auto size = std::filesystem::file_size(filePath, ec);
		if (ec || size == 0) return false;
	}
	return true;
}

bool ensureBakeOutputFolders(const std::filesystem::path& outputDir)
{
	std::filesystem::create_directories(outputDir / "source");
	std::filesystem::create_directories(outputDir / "lambertian");
	std::filesystem::create_directories(outputDir / "ggx");
	std::filesystem::create_directories(outputDir / "charlie");
	return std::filesystem::exists(outputDir / "source")
		&& std::filesystem::exists(outputDir / "lambertian")
		&& std::filesystem::exists(outputDir / "ggx")
		&& std::filesystem::exists(outputDir / "charlie");
}

bool validatePanoramaByCpuDecode(const std::string& panoramaPath, std::string& outError)
{
	int width = 0;
	int height = 0;
	int channels = 0;
	float* decoded = stbi_loadf(panoramaPath.c_str(), &width, &height, &channels, STBI_rgb_alpha);
	if (!decoded) {
		const char* reason = stbi_failure_reason();
		outError = reason ? std::string("Panorama decode failed: ") + reason : "Panorama decode failed";
		return false;
	}
	stbi_image_free(decoded);
	if (width <= 0 || height <= 0) {
		outError = "Panorama decode failed: invalid image size";
		return false;
	}
	return true;
}

bool runSampler(
	const std::string& panoramaPath,
	const std::string& outputPath,
	IBLLib::Distribution distribution,
	const EnvironmentIblBakeConfig& config,
	std::string& outError)
{
	const auto outputFormat = static_cast<IBLLib::OutputFormat>(config.outputFormat);
	const IBLLib::Result sampleResult = IBLLib::sample(
		panoramaPath.c_str(),
		outputPath.c_str(),
		nullptr,
		distribution,
		config.cubemapResolution,
		config.mipmapCount,
		config.sampleCount,
		outputFormat,
		config.lodBias,
		false);

	if (sampleResult != IBLLib::Result::Success) {
		outError = "IBLLib::sample failed with code "
			+ std::to_string(static_cast<int>(sampleResult))
			+ " (" + iblResultToText(sampleResult) + ")";
		logBakerMessage(outError);
		return false;
	}
	return true;
}
}

EnvironmentIblBaker::~EnvironmentIblBaker()
{
	reset();
}

bool EnvironmentIblBaker::start(const std::string& panoramaPath, const EnvironmentIblBakeConfig& config)
{
	if (isBusy()) return false;

	lastResult_ = {};
	currentPanoramaPath_ = panoramaPath;
	currentConfig_ = config;
	state_ = EnvironmentIblBakeState::Hashing;
	stateText_ = bakeStateToText(state_);

	if (panoramaPath.empty()) {
		state_ = EnvironmentIblBakeState::Failed;
		stateText_ = "Failed";
		lastResult_.errorText = "Panorama path is empty";
		return false;
	}

	if (!std::filesystem::exists(panoramaPath)) {
		state_ = EnvironmentIblBakeState::Failed;
		stateText_ = "Failed";
		lastResult_.errorText = "Panorama file does not exist";
		return false;
	}

	const std::string cacheKey = buildCacheKey(panoramaPath, config);
	if (cacheKey.empty()) {
		state_ = EnvironmentIblBakeState::Failed;
		stateText_ = "Failed";
		lastResult_.errorText = "Compute panorama cache key failed";
		return false;
	}

	const std::filesystem::path outputDirPath = std::filesystem::current_path() / "cache" / "ibl" / cacheKey;
	const std::string outputDir = outputDirPath.generic_string();
	if (validateCacheOutput(outputDir)) {
		lastResult_.success = true;
		lastResult_.cacheHit = true;
		lastResult_.cacheKey = cacheKey;
		lastResult_.outputDir = outputDir;
		lastResult_.selectionName = "cache/" + cacheKey;
		lastResult_.statusText = "CacheHit";
		state_ = EnvironmentIblBakeState::CacheHit;
		stateText_ = "CacheHit";
		return true;
	}

	state_ = EnvironmentIblBakeState::Baking;
	stateText_ = "Baking";
	worker_ = std::async(std::launch::async, [panoramaPath, config, cacheKey, outputDir]() {
		return runBakeTask(panoramaPath, config, cacheKey, outputDir);
	});
	return true;
}

void EnvironmentIblBaker::tick()
{
	if (state_ != EnvironmentIblBakeState::Baking) return;
	if (!worker_.valid()) {
		state_ = EnvironmentIblBakeState::Failed;
		stateText_ = "Failed";
		lastResult_.success = false;
		lastResult_.errorText = "Bake worker is invalid";
		return;
	}

	using namespace std::chrono_literals;
	if (worker_.wait_for(0ms) != std::future_status::ready) return;

	try {
		lastResult_ = worker_.get();
		if (lastResult_.success) {
			state_ = lastResult_.cacheHit ? EnvironmentIblBakeState::CacheHit : EnvironmentIblBakeState::Done;
			stateText_ = bakeStateToText(state_);
		}
		else {
			state_ = EnvironmentIblBakeState::Failed;
			stateText_ = "Failed";
			if (lastResult_.statusText.empty()) lastResult_.statusText = "Failed";
		}
	}
	catch (const std::exception& ex) {
		lastResult_ = {};
		lastResult_.success = false;
		lastResult_.errorText = std::string("Bake worker exception: ") + ex.what();
		state_ = EnvironmentIblBakeState::Failed;
		stateText_ = "Failed";
	}
	catch (...) {
		lastResult_ = {};
		lastResult_.success = false;
		lastResult_.errorText = "Bake worker unknown exception";
		state_ = EnvironmentIblBakeState::Failed;
		stateText_ = "Failed";
	}
}

void EnvironmentIblBaker::reset()
{
	if (worker_.valid()) {
		try {
			worker_.wait();
			(void)worker_.get();
		}
		catch (...) {
		}
	}
	state_ = EnvironmentIblBakeState::Idle;
	stateText_ = "Idle";
	currentPanoramaPath_.clear();
	lastResult_ = {};
}

bool EnvironmentIblBaker::isBusy() const
{
	return state_ == EnvironmentIblBakeState::Baking && worker_.valid();
}

EnvironmentIblBakeState EnvironmentIblBaker::getState() const
{
	return state_;
}

const std::string& EnvironmentIblBaker::getStateText() const
{
	return stateText_;
}

const std::string& EnvironmentIblBaker::getCurrentPanoramaPath() const
{
	return currentPanoramaPath_;
}

const EnvironmentIblBakeConfig& EnvironmentIblBaker::getCurrentConfig() const
{
	return currentConfig_;
}

const EnvironmentIblBakeResult& EnvironmentIblBaker::getLastResult() const
{
	return lastResult_;
}

std::string EnvironmentIblBaker::buildCacheKey(const std::string& panoramaPath, const EnvironmentIblBakeConfig& config)
{
	std::ifstream input(panoramaPath, std::ios::binary);
	if (!input.is_open()) return {};

	static constexpr uint64_t kFnvOffset = 1469598103934665603ull;
	static constexpr size_t kHashReadChunkSize = 64 * 1024;
	uint64_t hash = kFnvOffset;

	std::vector<char> readBuffer(kHashReadChunkSize, 0);
	if (readBuffer.empty()) return {};
	while (input.good()) {
		input.read(readBuffer.data(), readBuffer.size());
		const std::streamsize readSize = input.gcount();
		if (readSize > 0) hash = fnv1aAppend(hash, readBuffer.data(), static_cast<size_t>(readSize));
	}

	std::ostringstream configText;
	configText << "res=" << config.cubemapResolution
		<< ";mip=" << config.mipmapCount
		<< ";samples=" << config.sampleCount
		<< ";lodBias=" << config.lodBias
		<< ";format=" << config.outputFormat;
	const std::string configBytes = configText.str();
	hash = fnv1aAppend(hash, configBytes.data(), configBytes.size());

	return toHex(hash);
}

bool EnvironmentIblBaker::validateCacheOutput(const std::string& outputDir)
{
	return isBakeOutputReady(std::filesystem::path(outputDir));
}

EnvironmentIblBakeResult EnvironmentIblBaker::runBakeTask(
	const std::string& panoramaPath,
	const EnvironmentIblBakeConfig& config,
	const std::string& cacheKey,
	const std::string& outputDir)
{
	EnvironmentIblBakeResult result{};
	result.cacheKey = cacheKey;
	result.outputDir = outputDir;
	result.selectionName = "cache/" + cacheKey;
	result.statusText = "Baking";

	const std::filesystem::path outputRoot(outputDir);
	std::error_code ignoreError;
	if (std::filesystem::exists(outputRoot)) std::filesystem::remove_all(outputRoot, ignoreError);
	if (!ensureBakeOutputFolders(outputRoot)) {
		result.success = false;
		result.errorText = "Create cache output folders failed";
		result.statusText = "Failed";
		return result;
	}

	std::string decodeError;
	if (!validatePanoramaByCpuDecode(panoramaPath, decodeError)) {
		result.success = false;
		result.errorText = decodeError;
		result.statusText = "Failed";
		return result;
	}

	const std::string lambertPath = (outputRoot / "lambertian" / "diffuse.ktx2").generic_string();
	const std::string ggxPath = (outputRoot / "ggx" / "specular.ktx2").generic_string();
	const std::string charliePath = (outputRoot / "charlie" / "sheen.ktx2").generic_string();
	const std::string sourcePath = (outputRoot / "source" / "cubemap.ktx2").generic_string();

	std::string samplerError;
	if (!runSampler(panoramaPath, lambertPath, IBLLib::Distribution::Lambertian, config, samplerError)) {
		result.success = false;
		result.errorText = samplerError;
		result.statusText = "Failed";
		return result;
	}

	if (!runSampler(panoramaPath, ggxPath, IBLLib::Distribution::GGX, config, samplerError)) {
		result.success = false;
		result.errorText = samplerError;
		result.statusText = "Failed";
		return result;
	}

	if (!runSampler(panoramaPath, charliePath, IBLLib::Distribution::Charlie, config, samplerError)) {
		result.success = false;
		result.errorText = samplerError;
		result.statusText = "Failed";
		return result;
	}

	if (!std::filesystem::exists(ggxPath)) {
		result.success = false;
		result.errorText = "GGX output is missing";
		result.statusText = "Failed";
		return result;
	}
	std::filesystem::copy_file(ggxPath, sourcePath, std::filesystem::copy_options::overwrite_existing, ignoreError);

	if (!isBakeOutputReady(outputRoot)) {
		result.success = false;
		result.errorText = "Bake output validation failed";
		result.statusText = "Failed";
		return result;
	}

	std::ofstream meta((outputRoot / "meta.ini").string(), std::ios::trunc);
	if (meta.is_open()) {
		meta << "[Bake]\n";
		meta << "cache_key=" << cacheKey << "\n";
		meta << "panorama=" << panoramaPath << "\n";
		meta << "cubemap_resolution=" << config.cubemapResolution << "\n";
		meta << "mipmap_count=" << config.mipmapCount << "\n";
		meta << "sample_count=" << config.sampleCount << "\n";
		meta << "lod_bias=" << config.lodBias << "\n";
		meta << "output_format=" << config.outputFormat << "\n";
	}

	result.success = true;
	result.cacheHit = false;
	result.statusText = "Done";
	return result;
}
