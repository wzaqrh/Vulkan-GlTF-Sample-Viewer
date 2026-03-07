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

struct VertexData
{
	float posX;
	float posY;
	float posZ;
	float normalX;
	float normalY;
	float normalZ;
	uint color;
	float uvX;
	float uvY;
	float uv1X;
	float uv1Y;
	float tangentX;
	float tangentY;
	float tangentZ;
	float tangentW;
	uint blendIndex;
	float blendWeightX;
	float blendWeightY;
	float blendWeightZ;
	float blendWeightW;
};

layout(buffer_reference, scalar) readonly buffer VertexBufferRef
{
	VertexData data[];
};

layout(buffer_reference, scalar) readonly buffer IndexBufferRef
{
	uint data[];
};

layout(location = 0) out vec2 outUV0;
layout(location = 1) out vec2 outUV1;
layout(location = 2) flat out int outMaterialIndex;

void main()
{
	uint instanceIndex = uint(gl_InstanceIndex);
	InstanceGpu instanceData = u_InstanceArray[instanceIndex];
	PrimitiveGpu primitiveData = u_PrimitiveArray[instanceData.primitiveIndex];

	IndexBufferRef indexBuffer = IndexBufferRef(primitiveData.indexBufferAddress);
	uint index = indexBuffer.data[primitiveData.indexStart + uint(gl_VertexIndex)];

	VertexBufferRef vertexBuffer = VertexBufferRef(primitiveData.vertexBufferAddress);
	VertexData vertexData = vertexBuffer.data[primitiveData.vertexStart + index];

	vec3 position = vec3(vertexData.posX, vertexData.posY, vertexData.posZ);
	outUV0 = vec2(vertexData.uvX, vertexData.uvY);
	outUV1 = vec2(vertexData.uv1X, vertexData.uv1Y);
	outMaterialIndex = int(instanceData.materialIndex);

	vec4 worldPos = instanceData.model * vec4(position, 1.0);
	gl_Position = u_ProjectionMatrix * u_ViewMatrix * worldPos;
	gl_Position.z = max(gl_Position.z, 0.0);
}
