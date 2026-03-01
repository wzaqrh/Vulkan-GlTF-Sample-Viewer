#include "TimeProfile.h"

#include <ctime>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <unordered_map>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace
{
thread_local int g_timeProfileDepth = 0;

struct IntervalStat
{
	double totalMs = 0.0;
	uint64_t count = 0;
	std::chrono::steady_clock::time_point windowStart{};
	bool initialized = false;
};

std::mutex& getTimeProfileLogMutex()
{
	static std::mutex mutex;
	return mutex;
}

std::mutex& getTimeProfileStatMutex()
{
	static std::mutex mutex;
	return mutex;
}

std::unordered_map<std::string, IntervalStat>& getIntervalStats()
{
	static std::unordered_map<std::string, IntervalStat> stats;
	return stats;
}

std::string makeIndent(int depth)
{
	if (depth <= 0) return {};
	return std::string(static_cast<size_t>(depth) * 2u, ' ');
}

std::string formatNowTimestamp()
{
	const auto nowSystem = std::chrono::system_clock::now();
	const auto msPart = std::chrono::duration_cast<std::chrono::milliseconds>(nowSystem.time_since_epoch()) % std::chrono::milliseconds(1000);
	const std::time_t tt = std::chrono::system_clock::to_time_t(nowSystem);
	std::tm tmLocal{};
#if defined(_WIN32)
	localtime_s(&tmLocal, &tt);
#else
	localtime_r(&tt, &tmLocal);
#endif

	std::ostringstream ss;
	ss << std::put_time(&tmLocal, "%H:%M:%S")
	   << "." << std::setw(3) << std::setfill('0') << static_cast<int>(msPart.count());
	return ss.str();
}

void writeLogLine(const std::string& line)
{
	std::lock_guard<std::mutex> lock(getTimeProfileLogMutex());
	std::cout << line << std::endl;
#if defined(_WIN32)
	std::string dbgLine = line + "\n";
	OutputDebugStringA(dbgLine.c_str());
#endif
}
}

TimeProfileScope::TimeProfileScope(const char* name, Mode mode, uint32_t intervalMs)
	: name_(name ? name : "unknown")
	, mode_(mode)
	, intervalMs_(intervalMs)
	, depth_(g_timeProfileDepth++)
	, begin_(std::chrono::steady_clock::now())
{
}

TimeProfileScope::~TimeProfileScope()
{
	if (g_timeProfileDepth > 0) --g_timeProfileDepth;

	const auto end = std::chrono::steady_clock::now();
	const double ms = std::chrono::duration<double, std::milli>(end - begin_).count();
	if (mode_ == Mode::IntervalAverage) {
		logIntervalAverage(ms);
		return;
	}
	logInstant(ms);
}

void TimeProfileScope::logInstant(double ms) const
{
	std::ostringstream ss;
	ss << "[" << formatNowTimestamp() << "] "
	   << "[TimeProfile] "
	   << makeIndent(depth_)
	   << name_ << " : "
	   << std::fixed << std::setprecision(3) << ms << " ms";
	writeLogLine(ss.str());
}

void TimeProfileScope::logIntervalAverage(double ms) const
{
	const uint32_t interval = (intervalMs_ == 0u) ? TIMEPROFILE_INTERVAL_MS : intervalMs_;
	const auto now = std::chrono::steady_clock::now();

	std::lock_guard<std::mutex> lock(getTimeProfileStatMutex());
	auto& stats = getIntervalStats();
	auto& stat = stats[name_ ? name_ : "unknown"];
	if (!stat.initialized) {
		stat.initialized = true;
		stat.windowStart = now;
	}

	stat.totalMs += ms;
	stat.count += 1u;
	const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - stat.windowStart).count();
	if (elapsedMs < interval) return;

	const double avgMs = (stat.count > 0u) ? (stat.totalMs / static_cast<double>(stat.count)) : 0.0;
	std::ostringstream ss;
	ss << "[" << formatNowTimestamp() << "] "
	   << "[TimeProfileAvg/" << interval << "ms] "
	   << makeIndent(depth_)
	   << name_ << " : avg="
	   << std::fixed << std::setprecision(3) << avgMs
	   << " ms"
	   << " samples=" << stat.count;
	writeLogLine(ss.str());

	stat.totalMs = 0.0;
	stat.count = 0u;
	stat.windowStart = now;
}
