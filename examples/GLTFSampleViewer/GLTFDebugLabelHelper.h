#pragma once

#include "VulkanDebug.h"
#include "VulkanTexture.h"

class GLTFDebugLabelHelper
{
public:
	class ScopedCmdLabel
	{
	public:
		ScopedCmdLabel(VkCommandBuffer cmd, const std::string& caption, const glm::vec4& color = glm::vec4(0.2f, 0.6f, 0.95f, 1.0f));
		~ScopedCmdLabel();
		ScopedCmdLabel(const ScopedCmdLabel&) = delete;
		ScopedCmdLabel& operator=(const ScopedCmdLabel&) = delete;
	private:
		VkCommandBuffer cmd_ = VK_NULL_HANDLE;
	};

	explicit GLTFDebugLabelHelper(VkDevice device = VK_NULL_HANDLE);
	void setDevice(VkDevice device);

	void setBuffer(VkBuffer buffer, const std::string& name) const;
	void setImage(VkImage image, const std::string& name) const;
	void setImageView(VkImageView imageView, const std::string& name) const;
	void setSampler(VkSampler sampler, const std::string& name) const;
	void setFramebuffer(VkFramebuffer framebuffer, const std::string& name) const;
	void setRenderPass(VkRenderPass renderPass, const std::string& name) const;
	void setPipeline(VkPipeline pipeline, const std::string& name) const;
	void setPipelineLayout(VkPipelineLayout pipelineLayout, const std::string& name) const;
	void setDescriptorSetLayout(VkDescriptorSetLayout descriptorSetLayout, const std::string& name) const;
	void setTexture(const vks::Texture& texture, const std::string& name) const;

	void beginCmdLabel(VkCommandBuffer cmd, const std::string& caption, const glm::vec4& color = glm::vec4(0.2f, 0.6f, 0.95f, 1.0f)) const;
	void endCmdLabel(VkCommandBuffer cmd) const;

private:
	void setObjectName(uint64_t handle, VkObjectType type, const std::string& name) const;

private:
	VkDevice device_ = VK_NULL_HANDLE;
};
