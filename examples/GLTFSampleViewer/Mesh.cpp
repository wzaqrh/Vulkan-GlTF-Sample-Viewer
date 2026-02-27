#include "Mesh.h"
#include "AnimatedModel.h"
#include "ResourceUuid.h"

namespace
{
void collectGeometryData(AnimatedModelNode* node, std::vector<Mesh>& meshes, std::vector<Primitive>& primitives)
{
	if (!node) return;
	meshes.push_back(node->mesh);
	for (auto& primitive : node->mesh.primitives) {
		primitives.push_back(primitive);
	}
	for (auto* child : node->children) {
		collectGeometryData(child, meshes, primitives);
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
	id = createResourceUuid();
}

void Geometry::rebuild(const std::vector<AnimatedModelNode*>& roots)
{
	clear();
	for (auto* root : roots) {
		collectGeometryData(root, meshes, primitives);
	}
}
