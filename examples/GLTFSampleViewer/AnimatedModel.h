#pragma once
#include "gltfShaderStruct.h"
#include "Transform.h"
#include "BoundingBox.h"
#include "Mesh.h"
#include "SceneResourceHandle.h"
#include "Animation.h"
#include "GLTFConfig.h"
#include "bvh/v2/bbox.h"
#include "bvh/v2/bvh.h"
#include "bvh/v2/node.h"
#include "bvh/v2/vec.h"
#include <array>

enum DrawableType 
{
	kDrawble_Opaque,
	kDrawble_Cutout,
	kDrawble_Transmission,
	kDrawble_Transparent,
	kDrawble_Max
};
struct Drawable
{
	DrawableType type_ = kDrawble_Opaque;
	// ?? transmission / transparent ????????????
	float depth_ = 0;

	PushConsts pushConstant_;
	uint32_t firstIndex_ = 0;
	uint32_t indexCount_ = 0;
	std::array<VkDescriptorSet, 1> descriptorSets_;

	bool isValid() const { return indexCount_; }
	operator bool() const { return isValid(); }
	void draw(VkCommandBuffer commandBuffer, VkPipelineLayout pipelineLayout);
};
struct DrawableQueueGroup
{
	std::vector<Drawable> opaqueQueue_;
	std::vector<Drawable> cutoutQueue_;
	std::vector<Drawable> transmissionQueue_;
	std::vector<Drawable> transparentQueue_;

	void sortTransmissionQueueByDepth();
	void sortTransparentQueueByDepth();
};

struct AnimatedModelNode
{
	static constexpr uint32_t kInvalidIndex = ~0u;

	int nodeIndex = -1;
	uint32_t parentIndex = kInvalidIndex;
	std::vector<uint32_t> childrenIndices;
	Mesh mesh;
	int skinIndex = -1;

	glm::vec3 position, scale;
	glm::quat rotation;
	glm::mat4 localMatrix, bindMatrix, matrix;
	BoundingBox bbox;
};

class AnimatedModelNodeVector
{
public:
	using DrawableNodeBvhNode = bvh::v2::Node<float, 3>;
	using DrawableNodeBvh = bvh::v2::Bvh<DrawableNodeBvhNode>;
	using DrawableNodeBvhBBox = bvh::v2::BBox<float, 3>;
	using DrawableNodeBvhVec = bvh::v2::Vec<float, 3>;

private:
	std::vector<AnimatedModelNode> nodes_;
	std::vector<uint32_t> rootNodeIndices_;
	std::vector<int32_t> gltfToInternalIndex_;

	mutable bool drawableNodeBvhDirty_ = true;
	mutable std::vector<uint32_t> drawableNodeIndicesForBvh_;
	mutable std::vector<int32_t> drawableNodeLocalBoxIndexByNode_;
	mutable std::vector<BoundingBox> drawableNodeLocalBoxes_;
	mutable std::vector<DrawableNodeBvhBBox> drawableNodeBvhBoxes_;
	mutable std::vector<DrawableNodeBvhVec> drawableNodeBvhCenters_;
	mutable std::vector<uint32_t> drawableNodeVisibleIndices_;
	mutable DrawableNodeBvh drawableNodeBvh_;

public:
	void clear();
	bool empty() const { return nodes_.empty(); }
	size_t size() const { return nodes_.size(); }

	uint32_t addNode(const AnimatedModelNode& nodeTemplate, uint32_t parentIndex);
	AnimatedModelNode* tryGetNode(uint32_t index);
	const AnimatedModelNode* tryGetNode(uint32_t index) const;
	AnimatedModelNode* tryGetNodeByGltfIndex(int gltfNodeIndex);
	const AnimatedModelNode* tryGetNodeByGltfIndex(int gltfNodeIndex) const;
	int32_t tryGetInternalIndexByGltfIndex(int gltfNodeIndex) const;
	const std::vector<uint32_t>& rootNodeIndices() const { return rootNodeIndices_; }
	const std::vector<AnimatedModelNode>& nodes() const { return nodes_; }

	glm::mat4 getWorldMatrix(uint32_t index) const;
	BoundingBox getWorldBBox(uint32_t index) const;
	BoundingBox getWorldBBoxOfRoots() const;

	void invalidateBvh() const;
	void appendVisibleNodeWorldBBoxes(const glm::mat4& viewProjection, const glm::mat4& rootTransform, std::vector<BoundingBox>& outBoxes) const;
	void queryVisibleDrawableNodeIndices(const glm::mat4& viewProjectionWithRoot, std::vector<uint32_t>& outNodeIndices) const;
	void queryRayCandidateDrawableNodeIndices(const glm::vec3& rayOrigin, const glm::vec3& rayDirection, std::vector<uint32_t>& outNodeIndices) const;
	bool hasDrawableNodeBvhData() const;

private:
	void ensureDrawableNodeBvhCache() const;
	void collectDrawableNodesForBvh(uint32_t nodeIndex, const glm::mat4& parentMatrix) const;
};

struct Skin
{
	static constexpr uint32_t kMaxFramesInFlight = gltfviewer::kMaxFramesInFlight;

	std::string				name;
	int						rootNodeIndex = -1;
	std::vector<glm::mat4>	inverseBindMatrices;
	std::vector<int>		jointNodeIndexs;
	std::array<vks::Buffer, kMaxFramesInFlight> ssbos{};
	std::array<VkDescriptorSet, kMaxFramesInFlight> descriptorSets{};

	void destroy() {
		for (auto& ssbo : ssbos) {
			ssbo.destroy();
		}
	}

	bool isValid() const { return descriptorSets[0] != VK_NULL_HANDLE; }
	operator bool() const { return isValid(); }
};

class Camera1;
class AnimatedModel
{
public:
	gltfviewer::Uuid id_{};
	std::string debugName_;
	glm::mat4 rootTransform_ = glm::mat4(1.0f);
	vks::VulkanDevice* vulkanDevice_ = nullptr;
	VkDescriptorPool descriptorPool_ = VK_NULL_HANDLE;
	VkQueue queue_ = VK_NULL_HANDLE;

	VkDescriptorSetLayout skeletonDSLayout = VK_NULL_HANDLE;
	HGeometry geometry_;
	std::vector<HTexture> textures_;
	std::vector<HMaterial> materials_;
	HMaterial defaultMaterial_;
	AnimatedModelNodeVector nodes_;
	std::vector<Skin> skins_;
	Skin dummySkin_;
	std::vector<Animation> animations_;
	int animationIndex_ = 0;
	uint32_t frameIndex_ = 0;

public:
	AnimatedModel(vks::VulkanDevice* vulkanDevice, VkDescriptorPool descriptorPool, VkQueue queue);
	~AnimatedModel();
	void reset();
	void destroy();
	
	// glTF loading functions
	void loadNode(const tinygltf::Node& inputNode, int nodeIndex, const tinygltf::Model& input, uint32_t parentIndex,
		std::vector<uint32_t>& indexBuffer, std::vector<Vertex>& vertexBuffer, bool flipY);
	void loadAnimations(tinygltf::Model& input);
	void loadSkins(tinygltf::Model& input);
	void uploadSkinDescriptorSet2Gpu(std::vector<VkWriteDescriptorSet>& writeParams);
public:
	void getDrawableQueueGroupByNode(
		DrawableQueueGroup& drwQueGrp,
		Camera1& camera,
		uint32_t nodeIndex,
		const glm::mat4& rootTransform = glm::mat4(1.0f)) const;
	void getDrawableQueueGroup(
		DrawableQueueGroup& drwQueGrp,
		Camera1& camera,
		const glm::mat4& rootTransform = glm::mat4(1.0f)) const;
	void getDrawableQueueGroupCulled(
		DrawableQueueGroup& drwQueGrp,
		Camera1& camera,
		const glm::mat4& viewProjection,
		const glm::mat4& rootTransform = glm::mat4(1.0f)) const;
	void appendVisibleNodeWorldBBoxes(const glm::mat4& viewProjection, std::vector<BoundingBox>& outBoxes) const;
	void queryRayCandidateDrawableNodeIndices(const glm::vec3& rayOrigin, const glm::vec3& rayDirection, std::vector<uint32_t>& outIndices) const;
	bool hasDrawableNodeBvhData() const;
	glm::mat4 makeGroundTransformForTargetBBox(const BoundingBox& targetBBox, const glm::vec2& scaleXZ = glm::vec2(1.0f), float yOffset = 0.0f) const;

	std::vector<VkVertexInputAttributeDescription> getVertexAttributesDesc() const;
	BoundingBox getWorldBBox() const;

public:
	void updateJoints(uint32_t nodeIndex);
	void setAnimationTime(float currentTime);
	void setAnimationIndex(int animationIndex);
	void setFrameIndex(uint32_t frameIndex);
	int getAnimationIndex() const { return animationIndex_; }
	std::vector<std::string> getAnimationNames() const;
	bool hasSkin() const { return skins_.size() > 0; }

private:
	void clearDrawableNodeBvhCache();
	void invalidateDrawableNodeBvhCache();
	void queryVisibleDrawableNodeIndices(const glm::mat4& viewProjectionWithRoot, std::vector<uint32_t>& outIndices) const;
	void appendDrawableQueueGroupBySingleNode(
		DrawableQueueGroup& drwQueGrp,
		Camera1& camera,
		uint32_t nodeIndex,
		const glm::mat4& rootTransform) const;
};
using AnimatedModelPtr = std::shared_ptr<AnimatedModel>;
