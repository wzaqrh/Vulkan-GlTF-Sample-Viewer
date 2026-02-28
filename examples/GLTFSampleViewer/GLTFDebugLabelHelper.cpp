#include "GLTFDebugLabelHelper.h"

GLTFDebugLabelHelper::ScopedCmdLabel::ScopedCmdLabel(VkCommandBuffer cmd, const std::string& caption, const glm::vec4& color)
	: cmd_(cmd)
{
	if (cmd_) vks::debugutils::cmdBeginLabel(cmd_, caption, color);
}

GLTFDebugLabelHelper::ScopedCmdLabel::~ScopedCmdLabel()
{
	if (cmd_) vks::debugutils::cmdEndLabel(cmd_);
}

GLTFDebugLabelHelper::GLTFDebugLabelHelper(VkDevice device)
	: device_(device)
{
}

void GLTFDebugLabelHelper::setDevice(VkDevice device)
{
	device_ = device;
}

void GLTFDebugLabelHelper::setObjectName(uint64_t handle, VkObjectType type, const std::string& name) const
{
	if (!device_ || handle == 0 || name.empty()) return;
	vks::debugutils::setDebugName(device_, handle, type, name);
}

void GLTFDebugLabelHelper::setBuffer(VkBuffer buffer, const std::string& name) const
{
	setObjectName(reinterpret_cast<uint64_t>(buffer), VK_OBJECT_TYPE_BUFFER, name);
}

void GLTFDebugLabelHelper::setImage(VkImage image, const std::string& name) const
{
	setObjectName(reinterpret_cast<uint64_t>(image), VK_OBJECT_TYPE_IMAGE, name);
}

void GLTFDebugLabelHelper::setImageView(VkImageView imageView, const std::string& name) const
{
	setObjectName(reinterpret_cast<uint64_t>(imageView), VK_OBJECT_TYPE_IMAGE_VIEW, name);
}

void GLTFDebugLabelHelper::setSampler(VkSampler sampler, const std::string& name) const
{
	setObjectName(reinterpret_cast<uint64_t>(sampler), VK_OBJECT_TYPE_SAMPLER, name);
}

void GLTFDebugLabelHelper::setFramebuffer(VkFramebuffer framebuffer, const std::string& name) const
{
	setObjectName(reinterpret_cast<uint64_t>(framebuffer), VK_OBJECT_TYPE_FRAMEBUFFER, name);
}

void GLTFDebugLabelHelper::setRenderPass(VkRenderPass renderPass, const std::string& name) const
{
	setObjectName(reinterpret_cast<uint64_t>(renderPass), VK_OBJECT_TYPE_RENDER_PASS, name);
}

void GLTFDebugLabelHelper::setPipeline(VkPipeline pipeline, const std::string& name) const
{
	setObjectName(reinterpret_cast<uint64_t>(pipeline), VK_OBJECT_TYPE_PIPELINE, name);
}

void GLTFDebugLabelHelper::setPipelineLayout(VkPipelineLayout pipelineLayout, const std::string& name) const
{
	setObjectName(reinterpret_cast<uint64_t>(pipelineLayout), VK_OBJECT_TYPE_PIPELINE_LAYOUT, name);
}

void GLTFDebugLabelHelper::setDescriptorSetLayout(VkDescriptorSetLayout descriptorSetLayout, const std::string& name) const
{
	setObjectName(reinterpret_cast<uint64_t>(descriptorSetLayout), VK_OBJECT_TYPE_DESCRIPTOR_SET_LAYOUT, name);
}

void GLTFDebugLabelHelper::setTexture(const vks::Texture& texture, const std::string& name) const
{
	if (!texture) return;
	setImage(texture.image, name + ".Image");
	setImageView(texture.view, name + ".View");
	setSampler(texture.sampler, name + ".Sampler");
}

void GLTFDebugLabelHelper::beginCmdLabel(VkCommandBuffer cmd, const std::string& caption, const glm::vec4& color) const
{
	if (!cmd) return;
	vks::debugutils::cmdBeginLabel(cmd, caption, color);
}

void GLTFDebugLabelHelper::endCmdLabel(VkCommandBuffer cmd) const
{
	if (!cmd) return;
	vks::debugutils::cmdEndLabel(cmd);
}
