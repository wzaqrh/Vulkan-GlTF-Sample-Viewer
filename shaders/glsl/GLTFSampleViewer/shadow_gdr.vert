#version 450
#extension GL_ARB_shading_language_include : require
#extension GL_EXT_buffer_reference2 : require
#extension GL_EXT_scalar_block_layout : require
#extension GL_EXT_shader_explicit_arithmetic_types_int64 : require

#include "gltf2_constants.glsl"
#include "gdr_structs.glsl"

layout(std140, set = CAMERA_SET, binding = CAMERA_BINDING) uniform CameraUniforms
{
	mat4 u_ViewMatrix;
	mat4 u_ProjectionMatrix;
	vec3 u_Camera;
	float u_Exposure;
};

layout(std430, set = MATERIAL_MODEL_SET, binding = GDR_PRIMITIVE_ARRAY_BINDING) readonly buffer PrimitiveArrayBuffer
{
	PrimitiveGpu u_PrimitiveArray[];
};
layout(std430, set = MATERIAL_MODEL_SET, binding = GDR_INSTANCE_ARRAY_BINDING) readonly buffer InstanceArrayBuffer
{
	InstanceGpu u_InstanceArray[];
};

layout(buffer_reference, scalar) readonly buffer VertexBufferRef
{
	float data[];
};

layout(buffer_reference, scalar) readonly buffer IndexBufferRef
{
	uint data[];
};

void main()
{
	uint instanceIndex = uint(gl_InstanceIndex);
	InstanceGpu instanceData = u_InstanceArray[instanceIndex];
	PrimitiveGpu primitiveData = u_PrimitiveArray[instanceData.primitiveIndex];

	IndexBufferRef indexBuffer = IndexBufferRef(primitiveData.indexBufferAddress);
	uint index = indexBuffer.data[primitiveData.indexStart + uint(gl_VertexIndex)];

	VertexBufferRef vertexBuffer = VertexBufferRef(primitiveData.vertexBufferAddress);
	uint vertexStrideFloat = max(1u, primitiveData.vertexStride / 4u);
	uint vertexBase = (primitiveData.vertexStart + index) * vertexStrideFloat;
	vec3 position = vec3(
		vertexBuffer.data[vertexBase + 0u],
		vertexBuffer.data[vertexBase + 1u],
		vertexBuffer.data[vertexBase + 2u]);

	vec4 worldPos = instanceData.model * vec4(position, 1.0);
	gl_Position = u_ProjectionMatrix * u_ViewMatrix * worldPos;
	gl_Position.z = max(gl_Position.z, 0.0);
}
