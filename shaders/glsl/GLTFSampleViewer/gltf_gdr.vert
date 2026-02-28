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

layout(buffer_reference, scalar) readonly buffer VertexBufferRef;
layout(buffer_reference, scalar) readonly buffer IndexBufferRef;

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
    float tangent_w;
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

layout (location = 0) out vec3 outWorldPos;
layout (location = 1) out vec2 outUV0;
layout (location = 2) out vec2 outUV1;
layout (location = 3) out vec4 outColor;
layout (location = 4) out mat3 outTBN;
layout (location = 7) flat out int outMaterialIndex;

void main()
{
    uint instanceIndex = uint(gl_InstanceIndex);
    InstanceGpu instanceData = u_InstanceArray[instanceIndex];
    PrimitiveGpu primitiveData = u_PrimitiveArray[instanceData.primitiveIndex];

    IndexBufferRef indexBuffer = IndexBufferRef(primitiveData.indexBufferAddress);
    uint index = indexBuffer.data[primitiveData.indexStart + uint(gl_VertexIndex)];

    VertexBufferRef vertexBuffer = VertexBufferRef(primitiveData.vertexBufferAddress);
    VertexData vertexData = vertexBuffer.data[primitiveData.vertexStart + index];

    mat4 modelMatrix = instanceData.model;
    mat3 normalMatrix = mat3(instanceData.normal);

    vec3 normal = vec3(vertexData.normalX, vertexData.normalY, vertexData.normalZ);
    vec3 tangent = vec3(vertexData.tangentX, vertexData.tangentY, vertexData.tangentZ);
    vec3 position = vec3(vertexData.posX, vertexData.posY, vertexData.posZ);
    outColor = unpackUnorm4x8(vertexData.color);
    outUV0 = vec2(vertexData.uvX, vertexData.uvY);
    outUV1 = vec2(vertexData.uv1X, vertexData.uv1Y);

    vec3 n = normalize(normalMatrix * normal);
    vec3 t = normalize(normalMatrix * tangent);
    vec3 b = normalize(cross(n, t) * vertexData.tangent_w);
    outTBN = mat3(t, b, n);

    vec4 worldPos = modelMatrix * vec4(position, 1.0);
    outWorldPos = worldPos.xyz;
    outMaterialIndex = int(instanceData.materialIndex);
    gl_Position = u_ProjectionMatrix * u_ViewMatrix * worldPos;
}
