#pragma once
#include "BoundingBox.h"
#include "gltfShaderStruct.h"
#include "uuid.h"
#include <cstddef>
#include <type_traits>

struct AnimatedModelNode;
class AnimatedModelNodeVector;

struct Primitive
{
	gltfviewer::Uuid id;
	uint32_t firstIndex = 0;
	uint32_t indexCount = 0;
	int32_t materialIndex = 0;
	BoundingBox bbox;

	Primitive();
};

struct Mesh
{
	gltfviewer::Uuid id;
	std::vector<Primitive> primitives;

	Mesh();
};

struct VertexBuffer
{
	gltfviewer::Uuid id;
	VkBuffer buffer = VK_NULL_HANDLE;
	VkDeviceMemory memory = VK_NULL_HANDLE;

	VertexBuffer();
	void destroy(VkDevice device);
};

struct IndexBuffer
{
	gltfviewer::Uuid id;
	int count = 0;
	VkBuffer buffer = VK_NULL_HANDLE;
	VkDeviceMemory memory = VK_NULL_HANDLE;

	IndexBuffer();
	void destroy(VkDevice device);
};

struct Vertex
{
	glm::vec3 pos;
	glm::vec3 normal;
	glm::uint32 color;
	glm::vec2 uv;
	glm::vec2 uv1;
	glm::vec3 tangent;
	float tangent_w;
	uchar4 blendIndex;
	glm::vec4 blendWeight;
};

static_assert(std::is_standard_layout<Vertex>::value, "Vertex must be standard layout");
static_assert(offsetof(Vertex, pos) == 0, "Vertex.pos offset mismatch");
static_assert(offsetof(Vertex, normal) == 12, "Vertex.normal offset mismatch");
static_assert(offsetof(Vertex, color) == 24, "Vertex.color offset mismatch");
static_assert(offsetof(Vertex, uv) == 28, "Vertex.uv offset mismatch");
static_assert(offsetof(Vertex, uv1) == 36, "Vertex.uv1 offset mismatch");
static_assert(offsetof(Vertex, tangent) == 44, "Vertex.tangent offset mismatch");
static_assert(offsetof(Vertex, tangent_w) == 56, "Vertex.tangent_w offset mismatch");
static_assert(offsetof(Vertex, blendIndex) == 60, "Vertex.blendIndex offset mismatch");
static_assert(offsetof(Vertex, blendWeight) == 64, "Vertex.blendWeight offset mismatch");
static_assert(sizeof(Vertex) == 80, "Vertex size mismatch");

class Geometry
{
public:
	gltfviewer::Uuid id;
	std::vector<Mesh> meshes;
	std::vector<Primitive> primitives;
	std::vector<Vertex> cpuVertices;
	std::vector<uint32_t> cpuIndices;
	VertexBuffer vertexBuffer;
	IndexBuffer indexBuffer;

	Geometry();
	void destroy(VkDevice device);
	void clear();
	void rebuild(
		const AnimatedModelNodeVector& nodes,
		std::vector<Vertex>&& cpuVerticesIn = {},
		std::vector<uint32_t>&& cpuIndicesIn = {});
};
