#include "TaskThreadPool.h"
#include <algorithm>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace gltfviewer
{
class TaskThreadPool::Impl
{
public:
	~Impl()
	{
		stop();
	}

	void reset(uint32_t workerCount)
	{
		stop();
		if (workerCount == 0) return;

		stopRequested_ = false;
		workers_.reserve(workerCount);
		for (uint32_t workerIndex = 0; workerIndex < workerCount; ++workerIndex) {
			workers_.emplace_back([this]() { workerLoop(); });
		}
	}

	uint32_t workerCount() const
	{
		return static_cast<uint32_t>(workers_.size());
	}

	bool isEnabled() const
	{
		return !workers_.empty();
	}

	void enqueue(std::function<void()> task)
	{
		{
			std::lock_guard<std::mutex> lock(queueMutex_);
			tasks_.push_back(std::move(task));
		}
		queueCondition_.notify_one();
	}

private:
	void stop()
	{
		{
			std::lock_guard<std::mutex> lock(queueMutex_);
			stopRequested_ = true;
		}
		queueCondition_.notify_all();
		for (auto& worker : workers_) {
			if (worker.joinable()) worker.join();
		}
		workers_.clear();
		tasks_.clear();
		stopRequested_ = false;
	}

	void workerLoop()
	{
		for (;;) {
			std::function<void()> task;
			{
				std::unique_lock<std::mutex> lock(queueMutex_);
				queueCondition_.wait(lock, [this]() {
					return stopRequested_ || !tasks_.empty();
				});
				if (stopRequested_ && tasks_.empty()) return;
				task = std::move(tasks_.front());
				tasks_.pop_front();
			}
			task();
		}
	}

private:
	bool stopRequested_ = false;
	std::mutex queueMutex_;
	std::condition_variable queueCondition_;
	std::deque<std::function<void()>> tasks_;
	std::vector<std::thread> workers_;
};

TaskThreadPool::TaskThreadPool(uint32_t workerCount)
	: impl_(std::make_unique<Impl>())
{
	impl_->reset(workerCount);
}

TaskThreadPool::~TaskThreadPool() = default;

void TaskThreadPool::reset(uint32_t workerCount)
{
	impl_->reset(workerCount);
}

uint32_t TaskThreadPool::workerCount() const
{
	return impl_->workerCount();
}

bool TaskThreadPool::isEnabled() const
{
	return impl_->isEnabled();
}

void TaskThreadPool::parallelFor(size_t itemCount, size_t minItemsPerTask, const RangeTask& task)
{
	if (itemCount == 0 || !task) return;

	const size_t grainSize = std::max<size_t>(1, minItemsPerTask);
	const uint32_t backgroundWorkers = workerCount();
	if (backgroundWorkers == 0 || itemCount <= grainSize) {
		task(0, itemCount);
		return;
	}

	const size_t maxTaskCount = (itemCount + grainSize - 1) / grainSize;
	const size_t taskCount = std::min<size_t>(backgroundWorkers + 1ull, maxTaskCount);
	if (taskCount <= 1) {
		task(0, itemCount);
		return;
	}

	const size_t chunkSize = (itemCount + taskCount - 1) / taskCount;
	std::mutex completionMutex;
	std::condition_variable completionCondition;
	size_t remainingTasks = taskCount - 1;

	for (size_t taskIndex = 1; taskIndex < taskCount; ++taskIndex) {
		const size_t beginIndex = taskIndex * chunkSize;
		const size_t endIndex = std::min(itemCount, beginIndex + chunkSize);
		impl_->enqueue([beginIndex, endIndex, &task, &completionMutex, &completionCondition, &remainingTasks]() {
			if (beginIndex < endIndex) task(beginIndex, endIndex);
			{
				std::lock_guard<std::mutex> lock(completionMutex);
				--remainingTasks;
			}
			completionCondition.notify_one();
		});
	}

	const size_t mainTaskEnd = std::min(itemCount, chunkSize);
	task(0, mainTaskEnd);

	std::unique_lock<std::mutex> lock(completionMutex);
	completionCondition.wait(lock, [&remainingTasks]() {
		return remainingTasks == 0;
	});
}

uint32_t computeDefaultTaskThreadCount()
{
	const uint32_t hardwareThreads = std::thread::hardware_concurrency();
	if (hardwareThreads <= 1) return 0;
	return hardwareThreads - 1;
}
}
