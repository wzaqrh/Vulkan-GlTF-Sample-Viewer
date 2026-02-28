#include "MeshFactory.h"

void MeshFactory::destroyMesh(vks::VulkanDevice* vulkanDevice, VertexBuffer& vertexBuffer, IndexBuffer& indexBuffer) const
{
	if (!vulkanDevice) return;
	vertexBuffer.destroy(vulkanDevice->logicalDevice);
	indexBuffer.destroy(vulkanDevice->logicalDevice);
	indexBuffer.count = 0;
}

bool MeshFactory::createFromCpuBuffers(
	vks::VulkanDevice* vulkanDevice,
	VkQueue queue,
	const void* vertexData,
	size_t vertexCount,
	size_t vertexStride,
	const std::vector<uint32_t>& indices,
	VertexBuffer& outVertexBuffer,
	IndexBuffer& outIndexBuffer) const
{
	if (!vulkanDevice) return false;
	if (!vertexData || vertexCount == 0 || vertexStride == 0 || indices.empty()) return false;

	destroyMesh(vulkanDevice, outVertexBuffer, outIndexBuffer);

	const VkDeviceSize vertexBufferSize = static_cast<VkDeviceSize>(vertexCount * vertexStride);
	const VkDeviceSize indexBufferSize = static_cast<VkDeviceSize>(indices.size() * sizeof(uint32_t));
	outIndexBuffer.count = static_cast<int>(indices.size());

	struct StagingBuffer {
		VkBuffer buffer = VK_NULL_HANDLE;
		VkDeviceMemory memory = VK_NULL_HANDLE;
	} vertexStaging, indexStaging;

	VK_CHECK_RESULT(vulkanDevice->createBuffer(
		VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
		vertexBufferSize,
		&vertexStaging.buffer,
		&vertexStaging.memory,
		const_cast<void*>(vertexData)));
	VK_CHECK_RESULT(vulkanDevice->createBuffer(
		VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
		indexBufferSize,
		&indexStaging.buffer,
		&indexStaging.memory,
		const_cast<uint32_t*>(indices.data())));

	VK_CHECK_RESULT(vulkanDevice->createBuffer(
		VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
		VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
		vertexBufferSize,
		&outVertexBuffer.buffer,
		&outVertexBuffer.memory));
	VK_CHECK_RESULT(vulkanDevice->createBuffer(
		VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
		VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
		indexBufferSize,
		&outIndexBuffer.buffer,
		&outIndexBuffer.memory));

	VkCommandBuffer copyCmd = vulkanDevice->createCommandBuffer(VK_COMMAND_BUFFER_LEVEL_PRIMARY, true);
	VkBufferCopy copyRegion{};
	copyRegion.size = vertexBufferSize;
	vkCmdCopyBuffer(copyCmd, vertexStaging.buffer, outVertexBuffer.buffer, 1, &copyRegion);
	copyRegion.size = indexBufferSize;
	vkCmdCopyBuffer(copyCmd, indexStaging.buffer, outIndexBuffer.buffer, 1, &copyRegion);
	vulkanDevice->flushCommandBuffer(copyCmd, queue, true);

	const VkDevice device = vulkanDevice->logicalDevice;
	vkDestroyBuffer(device, vertexStaging.buffer, nullptr);
	vkFreeMemory(device, vertexStaging.memory, nullptr);
	vkDestroyBuffer(device, indexStaging.buffer, nullptr);
	vkFreeMemory(device, indexStaging.memory, nullptr);
	return true;
}
