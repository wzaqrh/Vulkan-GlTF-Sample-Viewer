#include "Mesh.h"
#include "ResourceUuid.h"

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
