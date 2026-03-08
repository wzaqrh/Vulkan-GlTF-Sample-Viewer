#version 450

layout(constant_id = 4) const int USE_SKELETON = 0;

layout(location = 0) in vec4 inPos;
layout(location = 3) in vec2 inUV0;
layout(location = 4) in vec2 inUV1;
layout(location = 6) in uvec4 inJointIndices;
layout(location = 7) in vec4 inJointWeights;

layout(push_constant) uniform PushConsts {
	mat4 u_ModelMatrix;
} pushConstants;

#define CAMERA_SET 1
#define CAMERA_BINDING 0
layout(std140, set = CAMERA_SET, binding = CAMERA_BINDING) uniform CameraUniforms
{
	mat4 u_ViewMatrix;
	mat4 u_ProjectionMatrix;
	vec3 u_Camera;
	float u_Exposure;
};

#define MATERIAL_MODEL_SET 3
#define MODEL_SET MATERIAL_MODEL_SET
#define SKELETON_BINDING 1
layout(std140, set = MODEL_SET, binding = SKELETON_BINDING) readonly buffer JointMatrices
{
	mat4 jointMatrices[];
};

layout(location = 0) out vec2 outUV0;
layout(location = 1) out vec2 outUV1;

void main()
{
	outUV0 = inUV0;
	outUV1 = inUV1;

	mat4 modelMatrix = pushConstants.u_ModelMatrix;
	if (USE_SKELETON != 0)
	{
		mat4 skinMat =
			inJointWeights.x * jointMatrices[int(inJointIndices.x)] +
			inJointWeights.y * jointMatrices[int(inJointIndices.y)] +
			inJointWeights.z * jointMatrices[int(inJointIndices.z)] +
			inJointWeights.w * jointMatrices[int(inJointIndices.w)];
		modelMatrix = modelMatrix * skinMat;
	}

	vec4 worldPos = modelMatrix * inPos;
	gl_Position = u_ProjectionMatrix * u_ViewMatrix * worldPos;
	gl_Position.z = max(gl_Position.z, 0.0);
}
