#pragma once

#include <chrono>
#include <cstdint>

#ifndef TIMEPROFILE_ENABLE
#define TIMEPROFILE_ENABLE 0
#endif

class TimeProfileScope
{
public:
	enum class Mode : uint8_t {
		Instant = 0,
		IntervalAverage = 1,
	};

	explicit TimeProfileScope(const char* name, Mode mode = Mode::Instant, uint32_t intervalMs = 0);
	~TimeProfileScope();

	TimeProfileScope(const TimeProfileScope&) = delete;
	TimeProfileScope& operator=(const TimeProfileScope&) = delete;

private:
	void logInstant(double ms) const;
	void logIntervalAverage(double ms) const;

	const char* name_ = nullptr;
	Mode mode_ = Mode::Instant;
	uint32_t intervalMs_ = 0;
	int depth_ = 0;
	std::chrono::steady_clock::time_point begin_{};
};

#ifndef TIMEPROFILE_INTERVAL_MS
#define TIMEPROFILE_INTERVAL_MS 1000u
#endif

#ifndef TIMEPROFILE_FUNCTION_USE_INTERVAL
#define TIMEPROFILE_FUNCTION_USE_INTERVAL 1
#endif

#define TP_CONCAT_IMPL(a, b) a##b
#define TP_CONCAT(a, b) TP_CONCAT_IMPL(a, b)

#if !TIMEPROFILE_ENABLE
#define TIMEPROFILE_SCOPE(name) ((void)0)
#define TIMEPROFILE_FUNCTION() ((void)0)
#define TIMEPROFILE_SCOPE_INTERVAL(name) ((void)0)
#define TIMEPROFILE_SCOPE_INTERVAL_MS(name, intervalMs) ((void)0)
#define TIMEPROFILE_FUNCTION_INTERVAL() ((void)0)
#define TIMEPROFILE_FUNCTION_INTERVAL_MS(intervalMs) ((void)0)
#define TIMEPROFILE_FUNCTION_AUTO() ((void)0)
#else
#define TIMEPROFILE_SCOPE(name) TimeProfileScope TP_CONCAT(_timeProfileScope_, __COUNTER__)(name, TimeProfileScope::Mode::Instant, 0u)
#define TIMEPROFILE_FUNCTION() TIMEPROFILE_SCOPE(__FUNCTION__)
#define TIMEPROFILE_SCOPE_INTERVAL(name) TimeProfileScope TP_CONCAT(_timeProfileScope_, __COUNTER__)(name, TimeProfileScope::Mode::IntervalAverage, TIMEPROFILE_INTERVAL_MS)
#define TIMEPROFILE_SCOPE_INTERVAL_MS(name, intervalMs) TimeProfileScope TP_CONCAT(_timeProfileScope_, __COUNTER__)(name, TimeProfileScope::Mode::IntervalAverage, static_cast<uint32_t>(intervalMs))
#define TIMEPROFILE_FUNCTION_INTERVAL() TIMEPROFILE_SCOPE_INTERVAL(__FUNCTION__)
#define TIMEPROFILE_FUNCTION_INTERVAL_MS(intervalMs) TIMEPROFILE_SCOPE_INTERVAL_MS(__FUNCTION__, intervalMs)
#if TIMEPROFILE_FUNCTION_USE_INTERVAL
#define TIMEPROFILE_FUNCTION_AUTO() TIMEPROFILE_FUNCTION_INTERVAL()
#else
#define TIMEPROFILE_FUNCTION_AUTO() TIMEPROFILE_FUNCTION()
#endif
#endif
