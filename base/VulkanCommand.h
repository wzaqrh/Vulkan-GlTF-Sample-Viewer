#pragma once

#include <cstddef>
#include <functional>
#include <vector>

#include "vulkan/vulkan.h"

namespace vks
{
class CommandTaskManager;

class VulkanCommand
{
public:
	using CompletionCallback = std::function<void(void)>;

	VulkanCommand() = default;
	VulkanCommand(CommandTaskManager* manager, VkCommandBuffer commandBuffer, VkQueue queue, bool freeCommandBufferOnComplete = true);

	VulkanCommand(const VulkanCommand&) = delete;
	VulkanCommand& operator=(const VulkanCommand&) = delete;
	VulkanCommand(VulkanCommand&& rhs) noexcept;
	VulkanCommand& operator=(VulkanCommand&& rhs) noexcept;
	~VulkanCommand() = default;

	bool begin();
	bool end();
	void submit();

	void onComplete(CompletionCallback callback);

	bool isValid() const { return manager_ != nullptr && commandBuffer_ != VK_NULL_HANDLE; }
	bool isSubmitted() const { return submitted_; }
	bool isRecording() const { return recording_; }

	VkCommandBuffer getCommandBuffer() const { return commandBuffer_; }
	VkQueue getQueue() const { return queue_; }

private:
	friend class VulkanCommandRAII;

	CommandTaskManager* manager_ = nullptr;
	VkCommandBuffer commandBuffer_ = VK_NULL_HANDLE;
	VkQueue queue_ = VK_NULL_HANDLE;
	bool freeCommandBufferOnComplete_ = true;
	bool recording_ = false;
	bool ended_ = false;
	bool submitted_ = false;
	std::vector<CompletionCallback> completedCallbacks_{};
};

class VulkanCommandRAII
{
public:
	VulkanCommandRAII() = default;
	VulkanCommandRAII(std::nullptr_t);
	explicit VulkanCommandRAII(VulkanCommand* command);
	explicit VulkanCommandRAII(VulkanCommand&& command);
	VulkanCommandRAII(const VulkanCommandRAII&) = delete;
	VulkanCommandRAII& operator=(const VulkanCommandRAII&) = delete;
	VulkanCommandRAII(VulkanCommandRAII&&) = default;
	VulkanCommandRAII& operator=(VulkanCommandRAII&&) = default;
	~VulkanCommandRAII();

	VulkanCommand* command();
	const VulkanCommand* command() const;

private:
	VulkanCommand command_{};
};
}
