#include "VulkanCommand.h"

#include "VulkanCommandTaskManager.h"

namespace vks
{
VulkanCommand::VulkanCommand(CommandTaskManager* manager, VkCommandBuffer commandBuffer, VkQueue queue, bool freeCommandBufferOnComplete)
	: manager_(manager)
	, commandBuffer_(commandBuffer)
	, queue_(queue)
	, freeCommandBufferOnComplete_(freeCommandBufferOnComplete)
{
}

VulkanCommand::VulkanCommand(VulkanCommand&& rhs) noexcept
{
	*this = std::move(rhs);
}

VulkanCommand& VulkanCommand::operator=(VulkanCommand&& rhs) noexcept
{
	if (this == &rhs) return *this;

	manager_ = rhs.manager_;
	commandBuffer_ = rhs.commandBuffer_;
	queue_ = rhs.queue_;
	freeCommandBufferOnComplete_ = rhs.freeCommandBufferOnComplete_;
	recording_ = rhs.recording_;
	ended_ = rhs.ended_;
	submitted_ = rhs.submitted_;
	completedCallbacks_ = std::move(rhs.completedCallbacks_);

	rhs.manager_ = nullptr;
	rhs.commandBuffer_ = VK_NULL_HANDLE;
	rhs.queue_ = VK_NULL_HANDLE;
	rhs.freeCommandBufferOnComplete_ = true;
	rhs.recording_ = false;
	rhs.ended_ = false;
	rhs.submitted_ = false;
	return *this;
}

bool VulkanCommand::begin()
{
	if (!isValid() || recording_ || submitted_) return false;

	VkCommandBufferBeginInfo beginInfo = vks::initializers::commandBufferBeginInfo();
	VK_CHECK_RESULT(vkBeginCommandBuffer(commandBuffer_, &beginInfo));
	recording_ = true;
	ended_ = false;
	return true;
}

bool VulkanCommand::end()
{
	if (!isValid() || !recording_ || submitted_) return false;
	VK_CHECK_RESULT(vkEndCommandBuffer(commandBuffer_));
	recording_ = false;
	ended_ = true;
	return true;
}

void VulkanCommand::submit()
{
	if (!isValid() || submitted_) return;
	if (!recording_ && !ended_) return;

	auto callbacks = std::move(completedCallbacks_);
	auto onCompleted = [callbacks = std::move(callbacks)]() mutable
	{
		for (auto& callback : callbacks)
		{
			if (callback) callback();
		}
	};
	manager_->submit(commandBuffer_, queue_, freeCommandBufferOnComplete_, std::move(onCompleted), !ended_);
	submitted_ = true;
	recording_ = false;
	ended_ = true;
}

void VulkanCommand::onComplete(CompletionCallback callback)
{
	if (!callback) return;
	completedCallbacks_.emplace_back(std::move(callback));
}

VulkanCommandRAII::VulkanCommandRAII(VulkanCommand&& command)
	: command_(std::move(command))
{
	command_.begin();
}

VulkanCommandRAII::VulkanCommandRAII(std::nullptr_t)
{
}

VulkanCommandRAII::VulkanCommandRAII(VulkanCommand* command)
{
	if (command) command_ = std::move(*command);
	if (command_.isValid()) command_.begin();
}

VulkanCommandRAII::~VulkanCommandRAII()
{
	if (!command_.isValid() || command_.isSubmitted()) return;
	command_.submit();
}

VulkanCommand* VulkanCommandRAII::command()
{
	return command_.isValid() ? &command_ : nullptr;
}

const VulkanCommand* VulkanCommandRAII::command() const
{
	return command_.isValid() ? &command_ : nullptr;
}
}
