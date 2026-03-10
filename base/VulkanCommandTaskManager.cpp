#include "VulkanCommandTaskManager.h"

#include <utility>

namespace vks
{
CommandTaskManager::CommandTaskManager(VulkanDevice *device, VkCommandPool commandPool)
	: device_(device)
	, commandPool_(commandPool)
{
	if (device_ && commandPool_ == VK_NULL_HANDLE) commandPool_ = device_->commandPool;
}

CommandTaskManager::~CommandTaskManager()
{
	collectCompleted(true);
}

VulkanCommand CommandTaskManager::allocPrimaryCmd(VkQueue queue, bool freeCommandBufferOnComplete)
{
	auto commandBuffer = createPrimaryCommandBuffer(false);
	return VulkanCommand(this, commandBuffer, queue, freeCommandBufferOnComplete);
}

VkCommandBuffer CommandTaskManager::createPrimaryCommandBuffer(bool begin) const
{
	if (device_ == nullptr || commandPool_ == VK_NULL_HANDLE) return VK_NULL_HANDLE;
	return device_->createCommandBuffer(VK_COMMAND_BUFFER_LEVEL_PRIMARY, commandPool_, begin);
}

CommandTaskManager::TaskHandle CommandTaskManager::submit(VkCommandBuffer commandBuffer, VkQueue queue, bool freeCommandBuffer, CompletionCallback onCompleted, bool endCommandBuffer)
{
	if (device_ == nullptr || commandBuffer == VK_NULL_HANDLE || queue == VK_NULL_HANDLE) return {};

	if (endCommandBuffer) VK_CHECK_RESULT(vkEndCommandBuffer(commandBuffer));

	VkSubmitInfo submitInfo = vks::initializers::submitInfo();
	submitInfo.commandBufferCount = 1;
	submitInfo.pCommandBuffers = &commandBuffer;

	VkFenceCreateInfo fenceInfo = vks::initializers::fenceCreateInfo(VK_FLAGS_NONE);
	VkFence fence = VK_NULL_HANDLE;
	VK_CHECK_RESULT(vkCreateFence(device_->logicalDevice, &fenceInfo, nullptr, &fence));
	VK_CHECK_RESULT(vkQueueSubmit(queue, 1, &submitInfo, fence));

	Task task{};
	task.commandBuffer = commandBuffer;
	task.commandPool = commandPool_;
	task.fence = fence;
	task.freeCommandBuffer = freeCommandBuffer;
	if (onCompleted) task.completedCallbacks.emplace_back(std::move(onCompleted));

	std::lock_guard<std::mutex> lock(tasksMutex_);
	task.id = nextTaskId_++;
	TaskHandle taskHandle{ task.id };
	pendingTasks_.emplace_back(std::move(task));
	return taskHandle;
}

void CommandTaskManager::wait(TaskHandle taskHandle)
{
	if (!taskHandle.isValid() || device_ == nullptr) return;

	VkFence waitFence = VK_NULL_HANDLE;
	{
		std::lock_guard<std::mutex> lock(tasksMutex_);
		for (const auto &task : pendingTasks_)
		{
			if (task.id != taskHandle.id) continue;
			waitFence = task.fence;
			break;
		}
	}

	if (waitFence == VK_NULL_HANDLE) return;
	VK_CHECK_RESULT(vkWaitForFences(device_->logicalDevice, 1, &waitFence, VK_TRUE, DEFAULT_FENCE_TIMEOUT));
	collectCompleted(false);
}

void CommandTaskManager::collectCompleted(bool waitAll)
{
	if (device_ == nullptr) return;

	std::vector<Task> completedTasks{};
	{
		std::lock_guard<std::mutex> lock(tasksMutex_);
		for (auto iter = pendingTasks_.begin(); iter != pendingTasks_.end();)
		{
			bool ready = false;
			if (waitAll)
			{
				VK_CHECK_RESULT(vkWaitForFences(device_->logicalDevice, 1, &iter->fence, VK_TRUE, DEFAULT_FENCE_TIMEOUT));
				ready = true;
			}
			else if (vkGetFenceStatus(device_->logicalDevice, iter->fence) == VK_SUCCESS)
			{
				ready = true;
			}

			if (!ready)
			{
				++iter;
				continue;
			}

			completedTasks.emplace_back(std::move(*iter));
			iter = pendingTasks_.erase(iter);
		}
	}

	for (auto &task : completedTasks)
	{
		releaseTask(task);
	}
}

void CommandTaskManager::releaseTask(Task &task)
{
	for (auto &callback : task.completedCallbacks)
	{
		if (callback) callback();
	}
	if (task.fence != VK_NULL_HANDLE)
	{
		vkDestroyFence(device_->logicalDevice, task.fence, nullptr);
		task.fence = VK_NULL_HANDLE;
	}
	if (task.freeCommandBuffer && task.commandBuffer != VK_NULL_HANDLE && task.commandPool != VK_NULL_HANDLE)
	{
		vkFreeCommandBuffers(device_->logicalDevice, task.commandPool, 1, &task.commandBuffer);
		task.commandBuffer = VK_NULL_HANDLE;
	}
}
}
