#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

namespace gltfviewer
{
class TaskThreadPool
{
public:
	using RangeTask = std::function<void(size_t beginIndex, size_t endIndex)>;

	explicit TaskThreadPool(uint32_t workerCount = 0);
	~TaskThreadPool();

	void reset(uint32_t workerCount);
	uint32_t workerCount() const;
	bool isEnabled() const;
	void parallelFor(size_t itemCount, size_t minItemsPerTask, const RangeTask& task);

private:
	class Impl;
	std::unique_ptr<Impl> impl_;
};

uint32_t computeDefaultTaskThreadCount();
}
