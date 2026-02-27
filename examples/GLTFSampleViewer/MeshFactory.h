#pragma once
#include "GltfShaderStruct.h"
#include "Mesh.h"
#include <cstddef>
#include <cstdint>
#include <vector>

class MeshFactory
{
public:
	bool createFromCpuBuffers(
		vks::VulkanDevice* vulkanDevice,
		VkQueue queue,
		const void* vertexData,
		size_t vertexCount,
		size_t vertexStride,
		const std::vector<uint32_t>& indices,
		VertexBuffer& outVertexBuffer,
		IndexBuffer& outIndexBuffer) const;

	void destroyMesh(vks::VulkanDevice* vulkanDevice, VertexBuffer& vertexBuffer, IndexBuffer& indexBuffer) const;
};
