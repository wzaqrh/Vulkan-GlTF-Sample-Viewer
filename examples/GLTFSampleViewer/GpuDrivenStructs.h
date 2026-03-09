#pragma once
#include "vulkanexamplebase.h"
#include <array>
#include <cstdint>

struct PrimitiveGpu
{
	uint64_t vertexBufferAddress = 0;
	uint64_t indexBufferAddress = 0;
	uint32_t vertexStride = 0;
	uint32_t indexStride = 4;
	uint32_t vertexStart = 0;
	uint32_t indexStart = 0;
	uint32_t vertexCount = 0;
	uint32_t indexCount = 0;
	uint32_t materialIndex = 0;
	uint32_t flags = 0;
	glm::vec4 sphereBounds = glm::vec4(0.0f);
};
static_assert(sizeof(PrimitiveGpu) % 16 == 0, "");

struct InstanceGpu
{
	glm::mat4 model = glm::mat4(1.0f);
	glm::mat4 normal = glm::mat4(1.0f);
	uint32_t primitiveIndex = 0;
	uint32_t materialIndex = 0;
	uint32_t instanceFlags = 0;
	uint32_t objectId = 0;
};
static_assert(sizeof(InstanceGpu) % 16 == 0, "");

struct GpuCullPushConstants
{
	uint32_t instanceStart = 0;
	uint32_t instanceCount = 0;
	uint32_t maxDrawCount = 0;
	uint32_t preserveDrawOrder = 0;
	std::array<glm::vec4, 6> frustumPlanes = {
		glm::vec4(0.0f),
		glm::vec4(0.0f),
		glm::vec4(0.0f),
		glm::vec4(0.0f),
		glm::vec4(0.0f),
		glm::vec4(0.0f)
	};
};
static_assert(sizeof(GpuCullPushConstants) == 112, "");
