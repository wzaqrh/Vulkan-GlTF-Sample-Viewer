#include "Mesh.h"
#include "AnimatedModel.h"
#include "ResourceUuid.h"

namespace
{
void collectGeometryData(const AnimatedModelNodeVector& nodes, uint32_t nodeIndex, std::vector<Mesh>& meshes, std::vector<Primitive>& primitives)
{
	const AnimatedModelNode* node = nodes.tryGetNode(nodeIndex);
	if (!node) return;

	meshes.push_back(node->mesh);
	for (auto& primitive : node->mesh.primitives) {
		primitives.push_back(primitive);
	}
	for (uint32_t childIndex : node->childrenIndices) {
		collectGeometryData(nodes, childIndex, meshes, primitives);
	}
}
}

Primitive::Primitive()
	: id(createResourceUuid())
{
}

Mesh::Mesh()
	: id(createResourceUuid())
{
}

VertexBuffer::VertexBuffer()
	: id(createResourceUuid())
{
}

void VertexBuffer::destroy(VkDevice device)
{
	vkSafeDestroyBuffer(device, this->buffer);
	vkSafeFreeMemory(device, this->memory);
	id = createResourceUuid();
}

IndexBuffer::IndexBuffer()
	: id(createResourceUuid())
{
}

void IndexBuffer::destroy(VkDevice device)
{
	vkSafeDestroyBuffer(device, this->buffer);
	vkSafeFreeMemory(device, this->memory);
	id = createResourceUuid();
}

Geometry::Geometry()
	: id(createResourceUuid())
{
}

void Geometry::destroy(VkDevice device)
{
	vertexBuffer.destroy(device);
	indexBuffer.destroy(device);
	indexBuffer.count = 0;
	clear();
}

void Geometry::clear()
{
	meshes.clear();
	primitives.clear();
	cpuVertices.clear();
	cpuIndices.clear();
	id = createResourceUuid();
}

void Geometry::rebuild(
	const AnimatedModelNodeVector& nodes,
	std::vector<Vertex>&& cpuVerticesIn,
	std::vector<uint32_t>&& cpuIndicesIn)
{
	clear();
	cpuVertices = std::move(cpuVerticesIn);
	cpuIndices = std::move(cpuIndicesIn);
	for (uint32_t rootIndex : nodes.rootNodeIndices()) {
		collectGeometryData(nodes, rootIndex, meshes, primitives);
	}
}
