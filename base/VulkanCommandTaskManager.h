#pragma once

#include "VulkanCommand.h"
#include "VulkanDevice.h"
#include <cstdint>
#include <functional>
#include <mutex>
#include <vector>

namespace vks
{
class CommandTaskManager
{
public:
	using CompletionCallback = std::function<void(void)>;

	struct TaskHandle
	{
		uint64_t id = 0;
		bool isValid() const { return id != 0; }
	};

	explicit CommandTaskManager(VulkanDevice *device, VkCommandPool commandPool = VK_NULL_HANDLE);
	~CommandTaskManager();

	VulkanCommand allocPrimaryCmd(VkQueue queue, bool freeCommandBufferOnComplete = true);
	VkCommandBuffer createPrimaryCommandBuffer(bool begin = true) const;
	TaskHandle      submit(VkCommandBuffer commandBuffer, VkQueue queue, bool freeCommandBuffer = true, CompletionCallback onCompleted = {}, bool endCommandBuffer = true);
	void            wait(TaskHandle taskHandle);
	void            collectCompleted(bool waitAll = false);

private:
	struct Task
	{
		uint64_t                         id = 0;
		VkCommandBuffer                  commandBuffer = VK_NULL_HANDLE;
		VkCommandPool                    commandPool = VK_NULL_HANDLE;
		VkFence                          fence = VK_NULL_HANDLE;
		bool                             freeCommandBuffer = true;
		std::vector<CompletionCallback>  completedCallbacks;
	};

private:
	void releaseTask(Task &task);

private:
	VulkanDevice         *device_ = nullptr;
	VkCommandPool         commandPool_ = VK_NULL_HANDLE;
	std::mutex            tasksMutex_{};
	std::vector<Task>     pendingTasks_{};
	uint64_t              nextTaskId_ = 1;
};
}
