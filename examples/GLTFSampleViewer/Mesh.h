#pragma once
#include "BoundingBox.h"
#include "gltfShaderStruct.h"
#include "uuid.h"

struct AnimatedModelNode;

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

class Geometry
{
public:
	gltfviewer::Uuid id;
	std::vector<Mesh> meshes;
	std::vector<Primitive> primitives;
	VertexBuffer vertexBuffer;
	IndexBuffer indexBuffer;

	Geometry();
	void destroy(VkDevice device);
	void clear();
	void rebuild(const std::vector<AnimatedModelNode*>& roots);
};
