struct PrimitiveGpu
{
    uint64_t vertexBufferAddress;
    uint64_t indexBufferAddress;
    uint vertexStride;
    uint indexStride;
    uint vertexStart;
    uint indexStart;
    uint vertexCount;
    uint indexCount;
    uint materialIndex;
    uint flags;
    vec4 sphereBounds;
};

struct InstanceGpu
{
    mat4 model;
    mat4 normal;
    uint primitiveIndex;
    uint materialIndex;
    uint instanceFlags;
    uint objectId;
};
