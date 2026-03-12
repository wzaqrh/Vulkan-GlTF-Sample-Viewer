#pragma once
#include <future>
#include <string>

enum class EnvironmentIblBakeState
{
	Idle = 0,
	Hashing,
	Baking,
	CacheHit,
	Done,
	Failed
};

struct EnvironmentIblBakeConfig
{
	uint32_t cubemapResolution = 256;
	uint32_t mipmapCount = 0;
	uint32_t sampleCount = 1024;
	float lodBias = 0.0f;
	uint32_t outputFormat = 37; // R8G8B8A8_UNORM
};

struct EnvironmentIblBakeResult
{
	bool success = false;
	bool cacheHit = false;
	std::string cacheKey;
	std::string outputDir;
	std::string selectionName;
	std::string statusText;
	std::string errorText;
};

class EnvironmentIblBaker
{
public:
	EnvironmentIblBaker() = default;
	~EnvironmentIblBaker();

	bool start(const std::string& panoramaPath, const EnvironmentIblBakeConfig& config);
	void tick();
	void reset();

	bool isBusy() const;
	EnvironmentIblBakeState getState() const;
	const std::string& getStateText() const;
	const std::string& getCurrentPanoramaPath() const;
	const EnvironmentIblBakeConfig& getCurrentConfig() const;
	const EnvironmentIblBakeResult& getLastResult() const;

private:
	static std::string buildCacheKey(const std::string& panoramaPath, const EnvironmentIblBakeConfig& config);
	static bool validateCacheOutput(const std::string& outputDir);
	static EnvironmentIblBakeResult runBakeTask(
		const std::string& panoramaPath,
		const EnvironmentIblBakeConfig& config,
		const std::string& cacheKey,
		const std::string& outputDir);

private:
	EnvironmentIblBakeState state_ = EnvironmentIblBakeState::Idle;
	std::string stateText_ = "Idle";
	std::string currentPanoramaPath_;
	EnvironmentIblBakeConfig currentConfig_{};
	EnvironmentIblBakeResult lastResult_{};
	std::future<EnvironmentIblBakeResult> worker_;
};

