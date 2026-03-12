#include "EnvironmentIblBaker.h"
#include "stb_image.h"
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace
{
const char* kSamplerSymbolName = "?sample@IBLLib@@YA?AW4Result@1@PEBD00W4Distribution@1@IIIW4OutputFormat@1@M_N@Z";

enum IblDistribution : unsigned int
{
	IblDistributionLambertian = 0u,
	IblDistributionGGX = 1u,
	IblDistributionCharlie = 2u
};

using IblSampleProc = int(__cdecl*)(const char*, const char*, const char*, unsigned int, unsigned int, unsigned int, unsigned int, unsigned int, float, bool);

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

#if defined(_WIN32)
std::wstring utf8ToWide(const std::string& input)
{
	if (input.empty()) return {};
	const int length = MultiByteToWideChar(CP_UTF8, 0, input.c_str(), -1, nullptr, 0);
	if (length <= 0) return {};
	std::wstring output;
	output.resize(static_cast<size_t>(length - 1));
	MultiByteToWideChar(CP_UTF8, 0, input.c_str(), -1, output.data(), length);
	return output;
}

std::vector<std::filesystem::path> buildSamplerDllCandidates()
{
	std::vector<std::filesystem::path> candidates;
	std::filesystem::path current = std::filesystem::current_path();
	for (int i = 0; i < 6; ++i) {
		candidates.push_back(current / "environment_assets" / "GltfIblSampler.dll");
		candidates.push_back(current / "bin" / "GltfIblSampler.dll");
		if (!current.has_parent_path()) break;
		current = current.parent_path();
	}
	candidates.push_back("GltfIblSampler.dll");
	return candidates;
}

bool runSampler(
	const std::string& panoramaPath,
	const std::string& outputCubePath,
	unsigned int distribution,
	const EnvironmentIblBakeConfig& config,
	std::string& outError)
{
	HMODULE module = nullptr;
	std::filesystem::path loadedPath;
	for (const auto& candidate : buildSamplerDllCandidates()) {
		if (!std::filesystem::exists(candidate) && candidate != std::filesystem::path("GltfIblSampler.dll")) continue;
		const std::wstring widePath = utf8ToWide(candidate.generic_string());
		module = LoadLibraryW(widePath.c_str());
		if (module != nullptr) {
			loadedPath = candidate;
			break;
		}
	}
	if (!module) {
		outError = "Load GltfIblSampler.dll failed";
		return false;
	}

	IblSampleProc sampleProc = reinterpret_cast<IblSampleProc>(GetProcAddress(module, kSamplerSymbolName));
	if (!sampleProc) {
		FreeLibrary(module);
		outError = "GetProcAddress for IBLLib::sample failed";
		return false;
	}

	const int sampleResult = sampleProc(
		panoramaPath.c_str(),
		outputCubePath.c_str(),
		nullptr,
		distribution,
		config.cubemapResolution,
		config.mipmapCount,
		config.sampleCount,
		config.outputFormat,
		config.lodBias,
		false);

	FreeLibrary(module);

	if (sampleResult != 0) {
		outError = "IBLLib::sample failed with code " + std::to_string(sampleResult) + ", dll=" + loadedPath.generic_string();
		return false;
	}
	return true;
}
#endif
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
	uint64_t hash = kFnvOffset;

	std::array<char, 1024 * 1024> readBuffer{};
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

#if defined(_WIN32)
	const std::string lambertPath = (outputRoot / "lambertian" / "diffuse.ktx2").generic_string();
	const std::string ggxPath = (outputRoot / "ggx" / "specular.ktx2").generic_string();
	const std::string charliePath = (outputRoot / "charlie" / "sheen.ktx2").generic_string();
	const std::string sourcePath = (outputRoot / "source" / "cubemap.ktx2").generic_string();

	std::string samplerError;
	if (!runSampler(panoramaPath, lambertPath, IblDistributionLambertian, config, samplerError)) {
		result.success = false;
		result.errorText = samplerError;
		result.statusText = "Failed";
		return result;
	}

	if (!runSampler(panoramaPath, ggxPath, IblDistributionGGX, config, samplerError)) {
		result.success = false;
		result.errorText = samplerError;
		result.statusText = "Failed";
		return result;
	}

	if (!runSampler(panoramaPath, charliePath, IblDistributionCharlie, config, samplerError)) {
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
#else
	result.success = false;
	result.errorText = "Environment IBL bake is currently supported on Win32 only";
	result.statusText = "Failed";
	return result;
#endif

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
