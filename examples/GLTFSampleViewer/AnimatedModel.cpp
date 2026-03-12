#include "AnimatedModel.h"
#include "Camera.h"
#include "Material.h"
#include "frustum.hpp"
#include "bvh/v2/default_builder.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <cstring>
#include <limits>
#include <span>

namespace
{
bvh::v2::BBox<float, 3> toBvhBBox(const BoundingBox& bbox)
{
	return bvh::v2::BBox<float, 3>(
		bvh::v2::Vec<float, 3>(bbox.min.x, bbox.min.y, bbox.min.z),
		bvh::v2::Vec<float, 3>(bbox.max.x, bbox.max.y, bbox.max.z));
}

bvh::v2::Vec<float, 3> toBvhCenter(const BoundingBox& bbox)
{
	const glm::vec3 center = bbox.center();
	return bvh::v2::Vec<float, 3>(center.x, center.y, center.z);
}

void appendVisibleNodeIndicesFromBvh(
	const AnimatedModelNodeVector::DrawableNodeBvh& bvh,
	const vks::Frustum& frustum,
	std::vector<uint32_t>& outNodeIndices)
{
	outNodeIndices.clear();
	if (bvh.nodes.empty()) return;

	std::vector<uint32_t> stack;
	stack.reserve(64);
	stack.push_back(0u);

	while (!stack.empty()) {
		const uint32_t nodeIndex = stack.back();
		stack.pop_back();
		if (nodeIndex >= bvh.nodes.size()) continue;

		const auto& node = bvh.nodes[nodeIndex];
		const auto bbox = node.get_bbox();
		const glm::vec3 bboxMin(bbox.min[0], bbox.min[1], bbox.min[2]);
		const glm::vec3 bboxMax(bbox.max[0], bbox.max[1], bbox.max[2]);
		if (!frustum.checkAABB(bboxMin, bboxMax)) continue;

		if (node.is_leaf()) {
			const size_t begin = node.index.first_id();
			const size_t end = begin + node.index.prim_count();
			for (size_t i = begin; i < end; ++i) {
				if (i >= bvh.prim_ids.size()) continue;
				const size_t primId = bvh.prim_ids[i];
				outNodeIndices.push_back(static_cast<uint32_t>(primId));
			}
		}
		else {
			const uint32_t firstChild = static_cast<uint32_t>(node.index.first_id());
			stack.push_back(firstChild);
			stack.push_back(firstChild + 1u);
		}
	}
}

bool intersectRayAABB(
	const glm::vec3& rayOrigin,
	const glm::vec3& rayDirection,
	const glm::vec3& boxMin,
	const glm::vec3& boxMax)
{
	constexpr float kEpsilon = 1e-6f;
	float tMin = 0.0f;
	float tMax = std::numeric_limits<float>::max();

	for (int axis = 0; axis < 3; ++axis) {
		const float originAxis = rayOrigin[axis];
		const float directionAxis = rayDirection[axis];
		const float minAxis = boxMin[axis];
		const float maxAxis = boxMax[axis];

		if (std::abs(directionAxis) <= kEpsilon) {
			if (originAxis < minAxis || originAxis > maxAxis) return false;
			continue;
		}

		float t0 = (minAxis - originAxis) / directionAxis;
		float t1 = (maxAxis - originAxis) / directionAxis;
		if (t0 > t1) std::swap(t0, t1);

		tMin = std::max(tMin, t0);
		tMax = std::min(tMax, t1);
		if (tMax < tMin) return false;
	}
	return tMax >= 0.0f;
}

void appendRayCandidateNodeIndicesFromBvh(
	const AnimatedModelNodeVector::DrawableNodeBvh& bvh,
	const glm::vec3& rayOrigin,
	const glm::vec3& rayDirection,
	std::vector<uint32_t>& outNodeIndices)
{
	outNodeIndices.clear();
	if (bvh.nodes.empty()) return;

	std::vector<uint32_t> stack;
	stack.reserve(64);
	stack.push_back(0u);

	while (!stack.empty()) {
		const uint32_t nodeIndex = stack.back();
		stack.pop_back();
		if (nodeIndex >= bvh.nodes.size()) continue;

		const auto& node = bvh.nodes[nodeIndex];
		const auto bbox = node.get_bbox();
		const glm::vec3 bboxMin(bbox.min[0], bbox.min[1], bbox.min[2]);
		const glm::vec3 bboxMax(bbox.max[0], bbox.max[1], bbox.max[2]);
		if (!intersectRayAABB(rayOrigin, rayDirection, bboxMin, bboxMax)) continue;

		if (node.is_leaf()) {
			const size_t begin = node.index.first_id();
			const size_t end = begin + node.index.prim_count();
			for (size_t i = begin; i < end; ++i) {
				if (i >= bvh.prim_ids.size()) continue;
				const size_t primId = bvh.prim_ids[i];
				outNodeIndices.push_back(static_cast<uint32_t>(primId));
			}
		}
		else {
			const uint32_t firstChild = static_cast<uint32_t>(node.index.first_id());
			stack.push_back(firstChild);
			stack.push_back(firstChild + 1u);
		}
	}
}
}

void AnimatedModelNodeVector::clear()
{
	nodes_.clear();
	rootNodeIndices_.clear();
	gltfToInternalIndex_.clear();
	invalidateBvh();
}

uint32_t AnimatedModelNodeVector::addNode(const AnimatedModelNode& nodeTemplate, uint32_t parentIndex)
{
	AnimatedModelNode node = nodeTemplate;
	const uint32_t nodeIndex = static_cast<uint32_t>(nodes_.size());
	node.parentIndex = parentIndex;
	node.childrenIndices.clear();

	nodes_.push_back(node);
	if (parentIndex != AnimatedModelNode::kInvalidIndex) {
		if (parentIndex < nodes_.size()) nodes_[parentIndex].childrenIndices.push_back(nodeIndex);
	}
	else {
		rootNodeIndices_.push_back(nodeIndex);
	}

	if (node.nodeIndex >= 0) {
		if (size_t(node.nodeIndex + 1) > gltfToInternalIndex_.size()) gltfToInternalIndex_.resize(size_t(node.nodeIndex + 1), -1);
		gltfToInternalIndex_[size_t(node.nodeIndex)] = int32_t(nodeIndex);
	}
	invalidateBvh();
	return nodeIndex;
}

AnimatedModelNode* AnimatedModelNodeVector::tryGetNode(uint32_t index)
{
	if (index >= nodes_.size()) return nullptr;
	return &nodes_[index];
}

const AnimatedModelNode* AnimatedModelNodeVector::tryGetNode(uint32_t index) const
{
	if (index >= nodes_.size()) return nullptr;
	return &nodes_[index];
}

AnimatedModelNode* AnimatedModelNodeVector::tryGetNodeByGltfIndex(int gltfNodeIndex)
{
	const int32_t internalIndex = tryGetInternalIndexByGltfIndex(gltfNodeIndex);
	if (internalIndex < 0) return nullptr;
	return tryGetNode(static_cast<uint32_t>(internalIndex));
}

const AnimatedModelNode* AnimatedModelNodeVector::tryGetNodeByGltfIndex(int gltfNodeIndex) const
{
	const int32_t internalIndex = tryGetInternalIndexByGltfIndex(gltfNodeIndex);
	if (internalIndex < 0) return nullptr;
	return tryGetNode(static_cast<uint32_t>(internalIndex));
}

int32_t AnimatedModelNodeVector::tryGetInternalIndexByGltfIndex(int gltfNodeIndex) const
{
	if (gltfNodeIndex < 0 || size_t(gltfNodeIndex) >= gltfToInternalIndex_.size()) return -1;
	return gltfToInternalIndex_[size_t(gltfNodeIndex)];
}

glm::mat4 AnimatedModelNodeVector::getWorldMatrix(uint32_t index) const
{
	const AnimatedModelNode* node = tryGetNode(index);
	if (!node) return glm::mat4(1.0f);

	glm::mat4 nodeMatrix = node->localMatrix;
	uint32_t currentParent = node->parentIndex;
	while (currentParent != AnimatedModelNode::kInvalidIndex) {
		const AnimatedModelNode* parent = tryGetNode(currentParent);
		if (!parent) break;
		nodeMatrix = parent->localMatrix * nodeMatrix;
		currentParent = parent->parentIndex;
	}
	return nodeMatrix;
}

BoundingBox AnimatedModelNodeVector::getWorldBBox(uint32_t index) const
{
	const AnimatedModelNode* node = tryGetNode(index);
	if (!node) return BoundingBox{};

	BoundingBox worldBBox;
	const glm::mat4 worldMatrix = getWorldMatrix(index);
	for (const auto& primitive : node->mesh.primitives) {
		worldBBox.merge(primitive.bbox.transform(worldMatrix));
	}
	for (uint32_t childIndex : node->childrenIndices) {
		worldBBox.merge(getWorldBBox(childIndex));
	}
	return worldBBox;
}

BoundingBox AnimatedModelNodeVector::getWorldBBoxOfRoots() const
{
	BoundingBox worldBBox;
	for (uint32_t rootIndex : rootNodeIndices_) {
		worldBBox.merge(getWorldBBox(rootIndex));
	}
	return worldBBox;
}

void AnimatedModelNodeVector::invalidateBvh() const
{
	drawableNodeBvhDirty_ = true;
	drawableNodeIndicesForBvh_.clear();
	drawableNodeLocalBoxIndexByNode_.clear();
	drawableNodeLocalBoxes_.clear();
	drawableNodeBvhBoxes_.clear();
	drawableNodeBvhCenters_.clear();
	drawableNodeVisibleIndices_.clear();
	drawableNodeBvh_.nodes.clear();
	drawableNodeBvh_.prim_ids.clear();
}

void AnimatedModelNodeVector::collectDrawableNodesForBvh(uint32_t nodeIndex, const glm::mat4& parentMatrix) const
{
	const AnimatedModelNode* node = tryGetNode(nodeIndex);
	if (!node) return;

	const glm::mat4 worldMatrix = parentMatrix * node->localMatrix;
	BoundingBox nodeLocalBox;
	bool hasDrawablePrimitive = false;
	for (const Primitive& primitive : node->mesh.primitives) {
		if (primitive.indexCount == 0) continue;
		hasDrawablePrimitive = true;
		if (!primitive.bbox) continue;
		nodeLocalBox.merge(primitive.bbox.transform(worldMatrix));
	}
	if (!nodeLocalBox && hasDrawablePrimitive && node->bbox) {
		nodeLocalBox.merge(node->bbox.transform(worldMatrix));
	}
	if (nodeLocalBox) {
		const int32_t localBoxIndex = static_cast<int32_t>(drawableNodeLocalBoxes_.size());
		drawableNodeIndicesForBvh_.push_back(nodeIndex);
		drawableNodeLocalBoxes_.push_back(nodeLocalBox);
		if (nodeIndex < drawableNodeLocalBoxIndexByNode_.size()) drawableNodeLocalBoxIndexByNode_[nodeIndex] = localBoxIndex;
	}

	for (uint32_t childIndex : node->childrenIndices) {
		collectDrawableNodesForBvh(childIndex, worldMatrix);
	}
}

void AnimatedModelNodeVector::ensureDrawableNodeBvhCache() const
{
	if (!drawableNodeBvhDirty_) return;
	drawableNodeBvhDirty_ = false;
	invalidateBvh();
	drawableNodeBvhDirty_ = false;

	if (nodes_.empty()) return;

	drawableNodeIndicesForBvh_.reserve(nodes_.size());
	drawableNodeLocalBoxIndexByNode_.assign(nodes_.size(), -1);
	drawableNodeLocalBoxes_.reserve(nodes_.size());
	for (uint32_t rootIndex : rootNodeIndices_) {
		collectDrawableNodesForBvh(rootIndex, glm::mat4(1.0f));
	}
	if (drawableNodeIndicesForBvh_.empty()) return;

	drawableNodeBvhBoxes_.reserve(drawableNodeLocalBoxes_.size());
	drawableNodeBvhCenters_.reserve(drawableNodeLocalBoxes_.size());
	for (const BoundingBox& localBox : drawableNodeLocalBoxes_) {
		drawableNodeBvhBoxes_.push_back(toBvhBBox(localBox));
		drawableNodeBvhCenters_.push_back(toBvhCenter(localBox));
	}

	bvh::v2::DefaultBuilder<DrawableNodeBvhNode>::Config config{};
	config.quality = bvh::v2::DefaultBuilder<DrawableNodeBvhNode>::Quality::Medium;
	drawableNodeBvh_ = bvh::v2::DefaultBuilder<DrawableNodeBvhNode>::build(
		std::span<const DrawableNodeBvhBBox>(drawableNodeBvhBoxes_.data(), drawableNodeBvhBoxes_.size()),
		std::span<const DrawableNodeBvhVec>(drawableNodeBvhCenters_.data(), drawableNodeBvhCenters_.size()),
		config);
}

void AnimatedModelNodeVector::queryVisibleDrawableNodeIndices(const glm::mat4& viewProjectionWithRoot, std::vector<uint32_t>& outNodeIndices) const
{
	ensureDrawableNodeBvhCache();

	const vks::Frustum frustum(viewProjectionWithRoot);
	outNodeIndices.clear();
	if (drawableNodeBvh_.nodes.size()) {
		appendVisibleNodeIndicesFromBvh(drawableNodeBvh_, frustum, drawableNodeVisibleIndices_);
	}
	else {
		drawableNodeVisibleIndices_.clear();
		drawableNodeVisibleIndices_.reserve(drawableNodeLocalBoxes_.size());
		for (uint32_t i = 0; i < drawableNodeLocalBoxes_.size(); ++i) {
			const BoundingBox& localBox = drawableNodeLocalBoxes_[i];
			if (!localBox) continue;
			if (!frustum.checkAABB(localBox.min, localBox.max)) continue;
			drawableNodeVisibleIndices_.push_back(i);
		}
	}

	outNodeIndices.reserve(drawableNodeVisibleIndices_.size());
	for (uint32_t visibleIndex : drawableNodeVisibleIndices_) {
		if (visibleIndex >= drawableNodeIndicesForBvh_.size()) continue;
		outNodeIndices.push_back(drawableNodeIndicesForBvh_[visibleIndex]);
	}
}

void AnimatedModelNodeVector::queryRayCandidateDrawableNodeIndices(
	const glm::vec3& rayOrigin,
	const glm::vec3& rayDirection,
	std::vector<uint32_t>& outNodeIndices) const
{
	ensureDrawableNodeBvhCache();

	outNodeIndices.clear();
	if (drawableNodeIndicesForBvh_.empty()) return;
	if (glm::length(rayDirection) <= 1e-6f) return;

	if (drawableNodeBvh_.nodes.size()) {
		appendRayCandidateNodeIndicesFromBvh(drawableNodeBvh_, rayOrigin, rayDirection, drawableNodeVisibleIndices_);
	}
	else {
		drawableNodeVisibleIndices_.clear();
		drawableNodeVisibleIndices_.reserve(drawableNodeLocalBoxes_.size());
		for (uint32_t i = 0; i < drawableNodeLocalBoxes_.size(); ++i) {
			const BoundingBox& localBox = drawableNodeLocalBoxes_[i];
			if (!localBox) continue;
			if (!intersectRayAABB(rayOrigin, rayDirection, localBox.min, localBox.max)) continue;
			drawableNodeVisibleIndices_.push_back(i);
		}
	}

	outNodeIndices.reserve(drawableNodeVisibleIndices_.size());
	for (uint32_t visibleIndex : drawableNodeVisibleIndices_) {
		if (visibleIndex >= drawableNodeIndicesForBvh_.size()) continue;
		outNodeIndices.push_back(drawableNodeIndicesForBvh_[visibleIndex]);
	}
}

bool AnimatedModelNodeVector::hasDrawableNodeBvhData() const
{
	ensureDrawableNodeBvhCache();
	return !drawableNodeIndicesForBvh_.empty() && !drawableNodeBvh_.nodes.empty();
}

void AnimatedModelNodeVector::appendVisibleNodeWorldBBoxes(
	const glm::mat4& viewProjection,
	const glm::mat4& rootTransform,
	std::vector<BoundingBox>& outBoxes) const
{
	ensureDrawableNodeBvhCache();
	if (drawableNodeIndicesForBvh_.empty()) return;

	std::vector<uint32_t> visibleNodeIndices;
	queryVisibleDrawableNodeIndices(viewProjection * rootTransform, visibleNodeIndices);
	for (uint32_t nodeIndex : visibleNodeIndices) {
		if (nodeIndex >= drawableNodeLocalBoxIndexByNode_.size()) continue;
		const int32_t localIndex = drawableNodeLocalBoxIndexByNode_[nodeIndex];
		if (localIndex < 0) continue;
		if (size_t(localIndex) >= drawableNodeLocalBoxes_.size()) continue;
		outBoxes.push_back(drawableNodeLocalBoxes_[size_t(localIndex)].transform(rootTransform));
	}
}

AnimatedModel::AnimatedModel(vks::VulkanDevice* vulkanDevice, VkDescriptorPool descriptorPool, VkQueue queue)
{
	vulkanDevice_ = vulkanDevice;
	descriptorPool_ = descriptorPool;
	queue_ = queue;

	std::vector<VkDescriptorSetLayoutBinding> setLayoutBinding(1, vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_VERTEX_BIT, SKELETON_BINDING));
	VkDescriptorSetLayoutCreateInfo descriptorSetLayoutCI_Params = vks::initializers::descriptorSetLayoutCreateInfo(setLayoutBinding.data(), setLayoutBinding.size());

	VkDescriptorSetLayoutBindingFlagsCreateInfo dsLayoutBindingFCInfo = {};
	std::vector<VkDescriptorBindingFlags> bindingFlags;
	{
		bindingFlags.push_back(VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT);
		dsLayoutBindingFCInfo.bindingCount = bindingFlags.size();
		dsLayoutBindingFCInfo.pBindingFlags = bindingFlags.data();
		dsLayoutBindingFCInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
		dsLayoutBindingFCInfo.pNext = nullptr;
		descriptorSetLayoutCI_Params.pNext = &dsLayoutBindingFCInfo;
	}

	VK_CHECK_RESULT(vkCreateDescriptorSetLayout(vulkanDevice_->logicalDevice, &descriptorSetLayoutCI_Params, nullptr, &skeletonDSLayout));
}
AnimatedModel::~AnimatedModel()
{
	destroy();
}
void AnimatedModel::destroy()
{
	vkSafeDestroyDescriptorSetLayout(vulkanDevice_->logicalDevice, skeletonDSLayout);
	reset();
}
void AnimatedModel::reset()
{
	nodes_.clear();
	animations_.clear();
	animationIndex_ = 0;
	debugName_.clear();
	rootTransform_ = glm::mat4(1.0f);
	clearDrawableNodeBvhCache();
	geometry_.reset();
	materials_.clear();
	textures_.clear();
	defaultMaterial_.reset();

	for (auto& skin : skins_) {
		for (auto& descriptorSet : skin.descriptorSets) {
			vkSafeFreeDescriptorSets(vulkanDevice_->logicalDevice, descriptorPool_, 1, descriptorSet);
		}
		skin.destroy();
	}
	skins_.clear();
	for (auto& descriptorSet : dummySkin_.descriptorSets) {
		vkSafeFreeDescriptorSets(vulkanDevice_->logicalDevice, descriptorPool_, 1, descriptorSet);
	}
	dummySkin_.destroy();
}

static void generateNormals(std::vector<Vertex>& vertex, uint32_t vertexStart, uint32_t vertexEnd,
	const std::vector<uint32_t>& indices, uint32_t indexStart, uint32_t indexEnd)
{
	for (int i = vertexStart; i < vertexEnd; ++i) {
		vertex[i].normal = glm::vec3(0);
	}

	for (size_t i = indexStart; i < indexEnd; i += 3) {
		uint32_t i0 = indices[i];
		uint32_t i1 = indices[i + 1];
		uint32_t i2 = indices[i + 2];

		const vec3& p0 = vertex[i0].pos;
		const vec3& p1 = vertex[i1].pos;;
		const vec3& p2 = vertex[i2].pos;;

		vec3 v10 = p1 - p0;
		vec3 v20 = p2 - p0;
		vec3 normal = glm::cross(v20, v10);

		vertex[i0].normal += normal;
		vertex[i1].normal += normal;
		vertex[i2].normal += normal;
	}

	for (int i = vertexStart; i < vertexEnd; ++i) {
		vertex[i].normal = glm::normalize(vertex[i].normal);
	}
}
static void generateTangents(std::vector<Vertex>& vertex, uint32_t vertexStart, uint32_t vertexEnd,
	const std::vector<uint32_t>& indices, uint32_t indexStart, uint32_t indexEnd) 
{
	for (int i = vertexStart; i < vertexEnd; ++i) {
		vertex[i].tangent = glm::vec3(0);
		vertex[i].tangent_w = 1;
	}

	for (size_t i = indexStart; i < indexEnd; i += 3) {
		uint32_t i0 = indices[i];
		uint32_t i1 = indices[i + 1];
		uint32_t i2 = indices[i + 2];

		const vec3& p0 = vertex[i0].pos;
		const vec3& p1 = vertex[i1].pos;;
		const vec3& p2 = vertex[i2].pos;;

		const vec2& uv0 = vertex[i0].uv;
		const vec2& uv1 = vertex[i1].uv;
		const vec2& uv2 = vertex[i2].uv;

		vec3 deltaPos1 = p1 - p0;
		vec3 deltaPos2 = p2 - p0;
		vec2 deltaUV1 = uv1 - uv0;
		vec2 deltaUV2 = uv2 - uv0;

		float f = 1.0f / (deltaUV1.x * deltaUV2.y - deltaUV1.y * deltaUV2.x);

		vec3 tangent = f * (deltaUV2.y * deltaPos1 - deltaUV1.y * deltaPos2);
		vertex[i0].tangent += tangent;
		vertex[i1].tangent += tangent;
		vertex[i2].tangent += tangent;
	}

	for (int i = vertexStart; i < vertexEnd; ++i) {
		vertex[i].tangent = glm::normalize(vertex[i].tangent);
		vertex[i].tangent_w = 1;
	}
}

struct AccessorDataView
{
	const uint8_t* data = nullptr;
	size_t stride = 0;
	size_t elementSize = 0;
	size_t componentSize = 0;
	int componentType = TINYGLTF_COMPONENT_TYPE_FLOAT;
	bool normalized = false;
	size_t componentCount = 0;
	std::vector<uint8_t> ownedData;
};

static size_t getAccessorByteStride(const tinygltf::Accessor& accessor, const tinygltf::BufferView* view)
{
	if (view) {
		const int byteStride = accessor.ByteStride(*view);
		if (byteStride > 0) return static_cast<size_t>(byteStride);
	}
	const size_t componentSize = tinygltf::GetComponentSizeInBytes(accessor.componentType);
	const size_t componentCount = tinygltf::GetNumComponentsInType(accessor.type);
	return componentSize * componentCount;
}

static uint32_t readUnsignedIndex(const uint8_t* data, int componentType)
{
	switch (componentType)
	{
	case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
		return static_cast<uint32_t>(data[0]);
	case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
	{
		uint16_t v = 0;
		memcpy(&v, data, sizeof(v));
		return static_cast<uint32_t>(v);
	}
	case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:
	{
		uint32_t v = 0;
		memcpy(&v, data, sizeof(v));
		return v;
	}
	default:
		return 0;
	}
}

static float readComponentAsFloat(const uint8_t* data, int componentType, bool normalized)
{
	switch (componentType)
	{
	case TINYGLTF_COMPONENT_TYPE_FLOAT:
	{
		float v = 0.0f;
		memcpy(&v, data, sizeof(v));
		return v;
	}
	case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
	{
		const uint8_t v = data[0];
		if (normalized) return static_cast<float>(v) / 255.0f;
		return static_cast<float>(v);
	}
	case TINYGLTF_COMPONENT_TYPE_BYTE:
	{
		int8_t v = 0;
		memcpy(&v, data, sizeof(v));
		if (!normalized) return static_cast<float>(v);
		return std::max(-1.0f, static_cast<float>(v) / 127.0f);
	}
	case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
	{
		uint16_t v = 0;
		memcpy(&v, data, sizeof(v));
		if (normalized) return static_cast<float>(v) / 65535.0f;
		return static_cast<float>(v);
	}
	case TINYGLTF_COMPONENT_TYPE_SHORT:
	{
		int16_t v = 0;
		memcpy(&v, data, sizeof(v));
		if (!normalized) return static_cast<float>(v);
		return std::max(-1.0f, static_cast<float>(v) / 32767.0f);
	}
	case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:
	{
		uint32_t v = 0;
		memcpy(&v, data, sizeof(v));
		if (normalized) return static_cast<float>(v) / 4294967295.0f;
		return static_cast<float>(v);
	}
	default:
		return 0.0f;
	}
}

static glm::vec2 readVec2(const uint8_t* data, const AccessorDataView& view)
{
	glm::vec2 v(0.0f);
	if (view.componentCount < 2 || view.componentSize == 0) return v;
	v.x = readComponentAsFloat(data + view.componentSize * 0, view.componentType, view.normalized);
	v.y = readComponentAsFloat(data + view.componentSize * 1, view.componentType, view.normalized);
	return v;
}

static glm::vec3 readVec3(const uint8_t* data, const AccessorDataView& view)
{
	glm::vec3 v(0.0f);
	if (view.componentCount < 3 || view.componentSize == 0) return v;
	v.x = readComponentAsFloat(data + view.componentSize * 0, view.componentType, view.normalized);
	v.y = readComponentAsFloat(data + view.componentSize * 1, view.componentType, view.normalized);
	v.z = readComponentAsFloat(data + view.componentSize * 2, view.componentType, view.normalized);
	return v;
}

static glm::vec4 readVec4(const uint8_t* data, const AccessorDataView& view)
{
	glm::vec4 v(0.0f);
	if (view.componentCount < 4 || view.componentSize == 0) return v;
	v.x = readComponentAsFloat(data + view.componentSize * 0, view.componentType, view.normalized);
	v.y = readComponentAsFloat(data + view.componentSize * 1, view.componentType, view.normalized);
	v.z = readComponentAsFloat(data + view.componentSize * 2, view.componentType, view.normalized);
	v.w = readComponentAsFloat(data + view.componentSize * 3, view.componentType, view.normalized);
	return v;
}

static uchar4 readJointIndices(const uint8_t* data, const AccessorDataView& view)
{
	if (view.componentCount < 4 || view.componentSize == 0) return uchar4(0);
	return uchar4(
		static_cast<uint8_t>(readUnsignedIndex(data + view.componentSize * 0, view.componentType)),
		static_cast<uint8_t>(readUnsignedIndex(data + view.componentSize * 1, view.componentType)),
		static_cast<uint8_t>(readUnsignedIndex(data + view.componentSize * 2, view.componentType)),
		static_cast<uint8_t>(readUnsignedIndex(data + view.componentSize * 3, view.componentType)));
}

static bool buildAccessorDataView(const tinygltf::Model& input, int accessorIndex, AccessorDataView& out)
{
	if (accessorIndex < 0 || accessorIndex >= static_cast<int>(input.accessors.size())) return false;
	const tinygltf::Accessor& accessor = input.accessors[accessorIndex];
	out.componentType = accessor.componentType;
	out.normalized = accessor.normalized;
	out.componentCount = tinygltf::GetNumComponentsInType(accessor.type);
	out.componentSize = tinygltf::GetComponentSizeInBytes(accessor.componentType);
	out.elementSize = out.componentSize * out.componentCount;
	if (out.elementSize == 0) return false;

	const tinygltf::BufferView* baseView = nullptr;
	if (accessor.bufferView >= 0 && accessor.bufferView < static_cast<int>(input.bufferViews.size())) {
		baseView = &input.bufferViews[accessor.bufferView];
	}
	out.stride = getAccessorByteStride(accessor, baseView);
	if (out.stride == 0) return false;

	if (accessor.sparse.isSparse && accessor.sparse.count > 0) {
		out.ownedData.assign(accessor.count * out.stride, 0u);
		if (baseView) {
			const auto& baseBuffer = input.buffers[baseView->buffer];
			const size_t baseStart = static_cast<size_t>(baseView->byteOffset + accessor.byteOffset);
			for (size_t i = 0; i < accessor.count; ++i) {
				const size_t srcOffset = baseStart + i * out.stride;
				const size_t dstOffset = i * out.stride;
				memcpy(out.ownedData.data() + dstOffset, baseBuffer.data.data() + srcOffset, out.elementSize);
			}
		}

		const auto& sparse = accessor.sparse;
		if (sparse.indices.bufferView < 0 || sparse.values.bufferView < 0) return false;
		const auto& indexView = input.bufferViews[sparse.indices.bufferView];
		const auto& valueView = input.bufferViews[sparse.values.bufferView];
		const auto& indexBuffer = input.buffers[indexView.buffer];
		const auto& valueBuffer = input.buffers[valueView.buffer];
		const size_t indexComponentSize = tinygltf::GetComponentSizeInBytes(sparse.indices.componentType);
		const size_t indexStart = static_cast<size_t>(indexView.byteOffset + sparse.indices.byteOffset);
		const size_t valueStart = static_cast<size_t>(valueView.byteOffset + sparse.values.byteOffset);
		for (size_t i = 0; i < sparse.count; ++i) {
			const uint8_t* indexPtr = indexBuffer.data.data() + indexStart + i * indexComponentSize;
			const uint32_t index = readUnsignedIndex(indexPtr, sparse.indices.componentType);
			if (index >= accessor.count) continue;
			const uint8_t* valuePtr = valueBuffer.data.data() + valueStart + i * out.elementSize;
			memcpy(out.ownedData.data() + static_cast<size_t>(index) * out.stride, valuePtr, out.elementSize);
		}
		out.data = out.ownedData.data();
		return true;
	}

	if (!baseView) return false;
	const auto& baseBuffer = input.buffers[baseView->buffer];
	out.data = reinterpret_cast<const uint8_t*>(&(baseBuffer.data[baseView->byteOffset + accessor.byteOffset]));
	return true;
}

void AnimatedModel::loadNode(const tinygltf::Node& inputNode, int nodeIndex, const tinygltf::Model& input, uint32_t parentIndex,
	std::vector<uint32_t>& indexBuffer, std::vector<Vertex>& vertexBuffer, bool flipY)
{
	AnimatedModelNode node{};
	node.nodeIndex = nodeIndex;
	node.parentIndex = parentIndex;
	node.bbox.reset();
	node.position = glm::vec3(0);
	node.rotation = glm::quat();
	node.scale = glm::vec3(1, 1, 1);
	node.matrix = glm::mat4(1.0f);
	if (inputNode.translation.size() == 3) node.position = glm::make_vec3(inputNode.translation.data());
	if (inputNode.rotation.size() == 4) node.rotation = glm::make_quat(inputNode.rotation.data());
	if (inputNode.scale.size() == 3) node.scale = glm::make_vec3(inputNode.scale.data());
	if (inputNode.matrix.size() == 16) {
		node.matrix = glm::make_mat4x4(inputNode.matrix.data());
		node.localMatrix = node.matrix;
	}
	else {
		node.localMatrix = Transform(node.position, node.rotation, node.scale).getMatrix();
	}
	node.bindMatrix = node.localMatrix;
	node.skinIndex = inputNode.skin;

	const uint32_t selfIndex = nodes_.addNode(node, parentIndex);
	AnimatedModelNode* selfNode = nodes_.tryGetNode(selfIndex);
	if (!selfNode) return;

	if (inputNode.mesh > -1) {
		const tinygltf::Mesh mesh = input.meshes[inputNode.mesh];
		for (size_t i = 0; i < mesh.primitives.size(); i++) {
			const tinygltf::Primitive& glTFPrimitive = mesh.primitives[i];
			uint32_t firstIndex = static_cast<uint32_t>(indexBuffer.size());
			uint32_t vertexStart = static_cast<uint32_t>(vertexBuffer.size());
			uint32_t indexCount = 0;
			bool hasNormalsAccessor = false;
			bool hasTangentsAccessor = false;
			std::vector<double> vertexMin, vertexMax;
			// Vertices
			{
				AccessorDataView positionView{};
				AccessorDataView normalView{};
				AccessorDataView tangentView{};
				AccessorDataView texCoordView{};
				AccessorDataView texCoord1View{};
				AccessorDataView jointView{};
				AccessorDataView weightView{};
				size_t vertexCount = 0;

				// Get buffer data for vertex positions
				if (glTFPrimitive.attributes.find("POSITION") != glTFPrimitive.attributes.end()) {
					const int accessorIndex = glTFPrimitive.attributes.find("POSITION")->second;
					if (!buildAccessorDataView(input, accessorIndex, positionView)) return;
					const tinygltf::Accessor& accessor = input.accessors[accessorIndex];
					vertexCount = accessor.count;
					for (auto v : accessor.minValues)
						vertexMin.push_back(v);
					for (auto v : accessor.maxValues)
						vertexMax.push_back(v);
				}
				// Get buffer data for vertex normals
				if (glTFPrimitive.attributes.find("NORMAL") != glTFPrimitive.attributes.end()) {
					const int accessorIndex = glTFPrimitive.attributes.find("NORMAL")->second;
					if (!buildAccessorDataView(input, accessorIndex, normalView)) return;
					hasNormalsAccessor = true;
				}
				// Get buffer data for vertex tangents
				if (glTFPrimitive.attributes.find("TANGENT") != glTFPrimitive.attributes.end()) {
					const int accessorIndex = glTFPrimitive.attributes.find("TANGENT")->second;
					if (!buildAccessorDataView(input, accessorIndex, tangentView)) return;
					hasTangentsAccessor = true;
				}
				// Get buffer data for vertex texture coordinates
				// glTF supports multiple sets, we only load the first one
				if (glTFPrimitive.attributes.find("TEXCOORD_0") != glTFPrimitive.attributes.end()) {
					const int accessorIndex = glTFPrimitive.attributes.find("TEXCOORD_0")->second;
					if (!buildAccessorDataView(input, accessorIndex, texCoordView)) return;
				}
				if (glTFPrimitive.attributes.find("TEXCOORD_1") != glTFPrimitive.attributes.end()) {
					const int accessorIndex = glTFPrimitive.attributes.find("TEXCOORD_1")->second;
					if (!buildAccessorDataView(input, accessorIndex, texCoord1View)) return;
				}

				if (glTFPrimitive.attributes.find("JOINTS_0") != glTFPrimitive.attributes.end())
				{
					const int accessorIndex = glTFPrimitive.attributes.find("JOINTS_0")->second;
					if (!buildAccessorDataView(input, accessorIndex, jointView)) return;
				}
				// Get vertex joint weights
				if (glTFPrimitive.attributes.find("WEIGHTS_0") != glTFPrimitive.attributes.end())
				{
					const int accessorIndex = glTFPrimitive.attributes.find("WEIGHTS_0")->second;
					if (!buildAccessorDataView(input, accessorIndex, weightView)) return;
				}

				// Append data to model's vertex buffer
				bool hasSkin = (jointView.data && weightView.data);
				for (size_t v = 0; v < vertexCount; v++) {
					Vertex vert{};
					if (!positionView.data) return;
					const uint8_t* positionData = positionView.data + v * positionView.stride;
					vert.pos = glm::vec4(readVec3(positionData, positionView), 1.0f);
					if (normalView.data) {
						const uint8_t* normalData = normalView.data + v * normalView.stride;
						vert.normal = glm::normalize(readVec3(normalData, normalView));
					}
					if (tangentView.data) {
						const uint8_t* tangentData = tangentView.data + v * tangentView.stride;
						const glm::vec4 tangent = readVec4(tangentData, tangentView);
						vert.tangent = glm::normalize(glm::vec3(tangent));
						vert.tangent_w = tangent.w;
					}
					vert.color = -1;
					if (texCoordView.data) {
						const uint8_t* uvData = texCoordView.data + v * texCoordView.stride;
						vert.uv = readVec2(uvData, texCoordView);
					}
					else {
						vert.uv = glm::vec2(0.0f);
					}
					if (texCoord1View.data) {
						const uint8_t* uv1Data = texCoord1View.data + v * texCoord1View.stride;
						vert.uv1 = readVec2(uv1Data, texCoord1View);
					}
					else {
						vert.uv1 = glm::vec2(0.0f);
					}
					if (hasSkin) {
						vert.blendIndex = readJointIndices(jointView.data + v * jointView.stride, jointView);
						vert.blendWeight = readVec4(weightView.data + v * weightView.stride, weightView);
					}
					else {
						vert.blendIndex = uchar4(0);
						vert.blendWeight = glm::vec4(0.0f);
					}
					if (flipY) {
						vert.pos.y = -vert.pos.y;
						vert.normal.y = -vert.normal.y;
					}
					vertexBuffer.push_back(vert);
				}
			}
			// Indices
			{
				AccessorDataView indexView{};
				if (!buildAccessorDataView(input, glTFPrimitive.indices, indexView)) return;
				const tinygltf::Accessor& accessor = input.accessors[glTFPrimitive.indices];

				indexCount += static_cast<uint32_t>(accessor.count);

				for (size_t index = 0; index < accessor.count; index++) {
					const uint8_t* indexPtr = indexView.data + index * indexView.stride;
					indexBuffer.push_back(readUnsignedIndex(indexPtr, indexView.componentType) + vertexStart);
				}
			}
			Primitive primitive{};
			primitive.firstIndex = firstIndex;
			primitive.indexCount = indexCount;
			primitive.materialIndex = glTFPrimitive.material;

			if (!hasNormalsAccessor) generateNormals(vertexBuffer, vertexStart, vertexBuffer.size(), indexBuffer, firstIndex, indexBuffer.size());
			if (!hasTangentsAccessor) generateTangents(vertexBuffer, vertexStart, vertexBuffer.size(), indexBuffer, firstIndex, indexBuffer.size());

			auto& bbox = selfNode->bbox;
			if (vertexMin.size() >= 3 && vertexMax.size() >= 3)
			{
				BoundingBox nodeBBox(toVec3(vertexMin), toVec3(vertexMax));
				bbox.merge(nodeBBox);
				primitive.bbox.merge(nodeBBox);
			}
			else
			{
				for (int i = vertexStart; i < vertexBuffer.size(); ++i) {
					bbox.merge(vertexBuffer[i].pos);
					primitive.bbox.merge(vertexBuffer[i].pos);
				}
			}

			selfNode->mesh.primitives.push_back(primitive);
		}
	}

	if (selfNode->bbox) {
		glm::vec3 center = selfNode->bbox.center();
		float radius = glm::distance(selfNode->bbox.max, center);
		selfNode->bbox = BoundingBox(center - vec3(radius), center + vec3(radius));
	}

	if (inputNode.children.size() > 0) {
		for (size_t i = 0; i < inputNode.children.size(); i++) {
			loadNode(input.nodes[inputNode.children[i]], inputNode.children[i], input, selfIndex, indexBuffer, vertexBuffer, flipY);
		}
	}
	invalidateDrawableNodeBvhCache();
}
void AnimatedModel::loadAnimations(tinygltf::Model& input)
{
	animations_.clear();
	for (auto& iAnimation : input.animations) {
		Animation ani;
		ani.load(input, iAnimation);
		animations_.push_back(ani);
	}
}
void AnimatedModel::loadSkins(tinygltf::Model& input)
{
	skins_.resize(input.skins.size());
	for (size_t i = 0; i < input.skins.size(); i++)
	{
		tinygltf::Skin glTFSkin = input.skins[i];

		auto& skinI = skins_[i];
		skinI.name = glTFSkin.name;
		skinI.rootNodeIndex = glTFSkin.skeleton;
		skinI.jointNodeIndexs = glTFSkin.joints;

		// Get the inverse bind matrices from the buffer associated to this skin
		if (glTFSkin.inverseBindMatrices > -1)
		{
			const tinygltf::Accessor& accessor = input.accessors[glTFSkin.inverseBindMatrices];
			AccessorDataView inverseBindView{};
			if (!buildAccessorDataView(input, glTFSkin.inverseBindMatrices, inverseBindView)) return;

			skinI.inverseBindMatrices.resize(accessor.count);
			for (size_t matrixIndex = 0; matrixIndex < accessor.count; ++matrixIndex) {
				glm::mat4 matrix(1.0f);
				const uint8_t* matrixData = inverseBindView.data + matrixIndex * inverseBindView.stride;
				memcpy(&matrix, matrixData, sizeof(glm::mat4));
				skinI.inverseBindMatrices[matrixIndex] = matrix;
			}

			// Store inverse bind matrices for this skin in a shader storage buffer object
			// To keep this sample simple, we create a host visible shader storage buffer
			VK_CHECK_RESULT(vulkanDevice_->createBuffer(
				VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
				&skinI.ssbos[0], sizeof(glm::mat4) * skinI.inverseBindMatrices.size(), skinI.inverseBindMatrices.data())
			);
			for (uint32_t frameIndex = 0; frameIndex < Skin::kMaxFramesInFlight; ++frameIndex) {
				if (frameIndex > 0) {
					VK_CHECK_RESULT(vulkanDevice_->createBuffer(
						VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
						&skinI.ssbos[frameIndex], sizeof(glm::mat4) * skinI.inverseBindMatrices.size(), skinI.inverseBindMatrices.data()));
				}
				VK_CHECK_RESULT(skinI.ssbos[frameIndex].map());
			}
		}

		std::array<VkDescriptorSetLayout, Skin::kMaxFramesInFlight> layouts{};
		layouts.fill(skeletonDSLayout);
		const VkDescriptorSetAllocateInfo allocInfo = vks::initializers::descriptorSetAllocateInfo(
			descriptorPool_, layouts.data(), Skin::kMaxFramesInFlight);
		VK_CHECK_RESULT(vkAllocateDescriptorSets(vulkanDevice_->logicalDevice, &allocInfo, skinI.descriptorSets.data()));
	}
	if (skins_.empty())
	{
		auto& skinI = dummySkin_;

		skinI.inverseBindMatrices.clear();
		skinI.inverseBindMatrices.push_back(glm::mat4(1.0f));

		VK_CHECK_RESULT(vulkanDevice_->createBuffer(
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			&skinI.ssbos[0], sizeof(glm::mat4) * skinI.inverseBindMatrices.size(), skinI.inverseBindMatrices.data())
		);
		for (uint32_t frameIndex = 0; frameIndex < Skin::kMaxFramesInFlight; ++frameIndex) {
			if (frameIndex > 0) {
				VK_CHECK_RESULT(vulkanDevice_->createBuffer(
					VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
					&skinI.ssbos[frameIndex], sizeof(glm::mat4) * skinI.inverseBindMatrices.size(), skinI.inverseBindMatrices.data()));
			}
			VK_CHECK_RESULT(skinI.ssbos[frameIndex].map());
		}

		std::array<VkDescriptorSetLayout, Skin::kMaxFramesInFlight> layouts{};
		layouts.fill(skeletonDSLayout);
		const VkDescriptorSetAllocateInfo allocInfo = vks::initializers::descriptorSetAllocateInfo(
			descriptorPool_, layouts.data(), Skin::kMaxFramesInFlight);
		VK_CHECK_RESULT(vkAllocateDescriptorSets(vulkanDevice_->logicalDevice, &allocInfo, skinI.descriptorSets.data()));
	}
}

void AnimatedModel::clearDrawableNodeBvhCache()
{
	nodes_.invalidateBvh();
}

void AnimatedModel::invalidateDrawableNodeBvhCache()
{
	nodes_.invalidateBvh();
}

void AnimatedModel::queryVisibleDrawableNodeIndices(const glm::mat4& viewProjectionWithRoot, std::vector<uint32_t>& outIndices) const
{
	nodes_.queryVisibleDrawableNodeIndices(viewProjectionWithRoot, outIndices);
}

void AnimatedModel::queryRayCandidateDrawableNodeIndices(
	const glm::vec3& rayOrigin,
	const glm::vec3& rayDirection,
	std::vector<uint32_t>& outIndices) const
{
	nodes_.queryRayCandidateDrawableNodeIndices(rayOrigin, rayDirection, outIndices);
}

void AnimatedModel::appendDrawableQueueGroupBySingleNode(
	DrawableQueueGroup& drwQueGrp,
	Camera1& camera,
	uint32_t nodeIndex,
	const glm::mat4& rootTransform) const
{
	const AnimatedModelNode* node = nodes_.tryGetNode(nodeIndex);
	if (!node || materials_.empty()) return;

	if (!node->mesh.primitives.empty()) {
		const glm::mat4 modelMatrix = rootTransform * nodes_.getWorldMatrix(nodeIndex);

		for (const Primitive& primitive : node->mesh.primitives) {
			if (primitive.indexCount == 0) continue;

			const Material* mtl = nullptr;
			if (primitive.materialIndex >= 0 && primitive.materialIndex < static_cast<int32_t>(materials_.size())) {
				mtl = materials_[primitive.materialIndex].get();
			}
			if (!mtl) mtl = defaultMaterial_.get();
			if (!mtl) continue;

			Drawable drawable;
			drawable.firstIndex_ = primitive.firstIndex;
			drawable.indexCount_ = primitive.indexCount;
			drawable.descriptorSets_[0] = mtl->getDescriptorSet(frameIndex_);
			drawable.pushConstant_.u_ModelMatrix = modelMatrix;

			const glm::vec3 bboxCenter = primitive.bbox ? primitive.bbox.center() : node->bbox.center();
			const glm::vec4 viewPos = camera.getViewMatrix() * modelMatrix * glm::vec4(bboxCenter, 1.0f);
			drawable.depth_ = -viewPos.z;

			if (mtl->properties.params.isFeatureEnabled(MTL_TEX_TRANSMISSION_BINDING)) {
				drawable.type_ = kDrawble_Transmission;
				drwQueGrp.transmissionQueue_.push_back(drawable);
			}
			else if (mtl->properties.params.u_AlphaMode == ALPHAMODE_MASK) {
				drawable.type_ = kDrawble_Cutout;
				drwQueGrp.cutoutQueue_.push_back(drawable);
			}
			else if (mtl->properties.params.u_AlphaMode == ALPHAMODE_OPAQUE) {
				drawable.type_ = kDrawble_Opaque;
				drwQueGrp.opaqueQueue_.push_back(drawable);
			}
			else {
				drawable.type_ = kDrawble_Transparent;
				drwQueGrp.transparentQueue_.push_back(drawable);
			}
		}
	}
}

bool AnimatedModel::hasDrawableNodeBvhData() const
{
	return nodes_.hasDrawableNodeBvhData();
}

void AnimatedModel::appendVisibleNodeWorldBBoxes(const glm::mat4& viewProjection, std::vector<BoundingBox>& outBoxes) const
{
	nodes_.appendVisibleNodeWorldBBoxes(viewProjection, rootTransform_, outBoxes);
}

void AnimatedModel::getDrawableQueueGroupCulled(
	DrawableQueueGroup& drwQueGrp,
	Camera1& camera,
	const glm::mat4& viewProjection,
	const glm::mat4& rootTransform) const
{
	if (materials_.empty()) return;
	if (!nodes_.hasDrawableNodeBvhData()) {
		getDrawableQueueGroup(drwQueGrp, camera, rootTransform);
		return;
	}

	std::vector<uint32_t> visibleNodeIndices;
	queryVisibleDrawableNodeIndices(viewProjection * rootTransform, visibleNodeIndices);
	for (uint32_t nodeIndex : visibleNodeIndices) {
		appendDrawableQueueGroupBySingleNode(drwQueGrp, camera, nodeIndex, rootTransform);
	}
}

struct CompareDrawableDepth
{
	bool operator()(const Drawable& l, const Drawable& r) const {
		return l.depth_ > r.depth_;
	}
};
void DrawableQueueGroup::sortTransmissionQueueByDepth()
{
	std::stable_sort(transmissionQueue_.begin(), transmissionQueue_.end(), CompareDrawableDepth());
}
void DrawableQueueGroup::sortTransparentQueueByDepth()
{
	std::stable_sort(transparentQueue_.begin(), transparentQueue_.end(), CompareDrawableDepth());
}
void Drawable::draw(VkCommandBuffer commandBuffer, VkPipelineLayout pipelineLayout)
{
	if (!isValid()) return;
	vkCmdPushConstants(commandBuffer, pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(pushConstant_), &pushConstant_);
	vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout, MATERIAL_SET, 1, descriptorSets_.data(), 0, nullptr);
	vkCmdDrawIndexed(commandBuffer, indexCount_, 1, firstIndex_, 0, 0);
}

void AnimatedModel::getDrawableQueueGroupByNode(
	DrawableQueueGroup& drwQueGrp,
	Camera1& camera,
	uint32_t nodeIndex,
	const glm::mat4& rootTransform) const
{
	const AnimatedModelNode* node = nodes_.tryGetNode(nodeIndex);
	if (!node) return;

	appendDrawableQueueGroupBySingleNode(drwQueGrp, camera, nodeIndex, rootTransform);
	for (uint32_t childIndex : node->childrenIndices) {
		getDrawableQueueGroupByNode(drwQueGrp, camera, childIndex, rootTransform);
	}
}
void AnimatedModel::getDrawableQueueGroup(
	DrawableQueueGroup& drwQueGrp,
	Camera1& camera,
	const glm::mat4& rootTransform) const
{
	for (uint32_t rootIndex : nodes_.rootNodeIndices()) {
		getDrawableQueueGroupByNode(drwQueGrp, camera, rootIndex, rootTransform);
	}
}

BoundingBox AnimatedModel::getWorldBBox() const
{
	return nodes_.getWorldBBoxOfRoots();
}

glm::mat4 AnimatedModel::makeGroundTransformForTargetBBox(const BoundingBox& targetBBox, const glm::vec2& scaleXZ, float yOffset) const
{
	const BoundingBox localBBox = getWorldBBox();
	if (!localBBox || !targetBBox) return glm::mat4(1.0f);

	constexpr float kEpsilon = 1e-5f;
	const glm::vec3 localSize = localBBox.size();
	const glm::vec3 targetSize = targetBBox.size();
	const float fitScaleX = targetSize.x / std::max(localSize.x, kEpsilon);
	const float fitScaleZ = targetSize.z / std::max(localSize.z, kEpsilon);
	const float fitScale = std::max(fitScaleX, fitScaleZ);

	const glm::vec3 scale(std::max(scaleXZ.x, kEpsilon) * fitScale, 1.0f, std::max(scaleXZ.y, kEpsilon) * fitScale);
	const glm::vec3 localCenter = localBBox.center();
	const glm::vec3 targetCenter = targetBBox.center();

	// 以包围盒中心为枢轴缩放，避免缩放和平移耦合导致地板偏移过远。
	const glm::mat4 scaleAroundCenter =
		glm::translate(glm::mat4(1.0f), localCenter) *
		glm::scale(glm::mat4(1.0f), scale) *
		glm::translate(glm::mat4(1.0f), -localCenter);
	const BoundingBox scaledBBox = localBBox.transform(scaleAroundCenter);
	// 经验性下沉一点，缓解包围盒误差引起的轻微穿插。
	const float groundDownBias = std::max(0.001f, std::max(targetSize.x, targetSize.z) * 0.001f);

	const glm::vec3 scaledCenter = scaledBBox.center();
	const glm::vec3 translation(
		targetCenter.x - scaledCenter.x,
		targetBBox.min.y - scaledBBox.max.y + yOffset - groundDownBias,
		targetCenter.z - scaledCenter.z
	);
	return glm::translate(glm::mat4(1.0f), translation) * scaleAroundCenter;
}

std::vector<VkVertexInputAttributeDescription> AnimatedModel::getVertexAttributesDesc() const
{
	const std::vector<VkVertexInputAttributeDescription> vertexInputAttributes = {
		vks::initializers::vertexInputAttributeDescription(0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, pos)),				// Location 0: Position
		vks::initializers::vertexInputAttributeDescription(0, 1, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, normal)),			// Location 1: Normal
		vks::initializers::vertexInputAttributeDescription(0, 2, VK_FORMAT_R8G8B8A8_UNORM, offsetof(Vertex, color)),				// Location 2: Color
		vks::initializers::vertexInputAttributeDescription(0, 3, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, uv)),				// Location 3: Texture coordinates
		vks::initializers::vertexInputAttributeDescription(0, 4, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, uv1)),				// Location 4: Texture coordinates
		vks::initializers::vertexInputAttributeDescription(0, 5, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, tangent)),		// Location 5: Tangent
		vks::initializers::vertexInputAttributeDescription(0, 6, VK_FORMAT_R8G8B8A8_UINT, offsetof(Vertex, blendIndex)),		// Location 6: Blend Index
		vks::initializers::vertexInputAttributeDescription(0, 7, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, blendWeight)),  // Location 7: Blend Weight
	};
	return vertexInputAttributes;
}

#define Eplison 1e-5
static float clamp(float minv, float maxv, float v) { return std::max(minv, std::min(minv, v)); }
static bool selectFrameByTime(const std::vector<float>& times, float curTime, int& frameIndex, float& fParam)
{
	if (times.empty()) return false;

	if (curTime <= times[0]) {
		frameIndex = 0;
		fParam = 0;
		return true;
	}
	for (int idx = 1; idx < times.size(); ++idx) {
		if (curTime < times[idx] && times[idx] - times[idx - 1] > Eplison) {
			frameIndex = idx - 1;
			fParam = (curTime - times[idx - 1]) / (times[idx] - times[idx - 1]);
			return true;
		}
	}
	frameIndex = times.size();
	fParam = 0;
	return true;
}
void AnimatedModel::updateJoints(uint32_t nodeIndex)
{
	AnimatedModelNode* node = nodes_.tryGetNode(nodeIndex);
	if (!node) return;

	if (node->skinIndex > -1)
	{
		glm::mat4 inverseTransform = glm::inverse(nodes_.getWorldMatrix(nodeIndex));
		
		Skin& skin = skins_[node->skinIndex];
		std::vector<glm::mat4> jointMatrices(skin.jointNodeIndexs.size(), glm::mat4(1.0));
		for (int i = 0; i < skin.jointNodeIndexs.size(); i++) {
			const int jointNodeIndex = skin.jointNodeIndexs[i];
			const int32_t internalJointIndex = nodes_.tryGetInternalIndexByGltfIndex(jointNodeIndex);
			if (internalJointIndex < 0) continue;

			jointMatrices[i] = inverseTransform * nodes_.getWorldMatrix(static_cast<uint32_t>(internalJointIndex)) * skin.inverseBindMatrices[i];
		}

		// Update ssbo
		skin.ssbos[frameIndex_].copyTo(jointMatrices.data(), jointMatrices.size() * sizeof(glm::mat4));
	}

	for (uint32_t childIndex : node->childrenIndices) {
		updateJoints(childIndex);
	}
}
void AnimatedModel::setAnimationTime(float currentTime)
{
	if (animationIndex_ >= animations_.size()) return;
	auto& animation = animations_[animationIndex_];
	if (animation.getDuration() <= Eplison) return;

	bool animationUpdated = false;
	currentTime = fmod(currentTime, animation.getDuration());
	for (int trackIndex = 0; trackIndex < animation.getTrackCount(); ++trackIndex)
	{
		const AnimationTrack& track = animation.getTrackByIndex(trackIndex);
		const int32_t trackInternalIndex = nodes_.tryGetInternalIndexByGltfIndex(track.nodeIndex);
		if (trackInternalIndex < 0) continue;
		AnimatedModelNode* trackNode = nodes_.tryGetNode(static_cast<uint32_t>(trackInternalIndex));
		if (!trackNode) continue;

		for (int samplerIndex = 0; samplerIndex < track.samplers.size(); ++samplerIndex) 
		{
			const AnimationSampler& sample = track.samplers[samplerIndex];
			if (!sample) continue;

			int frameIndex = 0;
			float fParam = 0;
			if (!selectFrameByTime(sample.times, currentTime, frameIndex, fParam)) continue;

			switch (static_cast<EAnimationTargetPath>(samplerIndex))
			{
			case kATPath_Translation: {
				if (frameIndex < sample.translation.size())
					trackNode->position = (glm::mix(sample.translation[frameIndex], sample.translation[frameIndex + 1], fParam));
				else
					trackNode->position = (sample.translation.back());
			}break;
			case kATPath_Rotation: {
				if (frameIndex < sample.rotation.size())
					trackNode->rotation = (glm::slerp(sample.rotation[frameIndex], sample.rotation[frameIndex + 1], fParam));
				else
					trackNode->rotation = (sample.rotation.back());
			}break;
			case kATPath_Scale: {
				if (frameIndex < sample.scale.size())
					trackNode->scale = (glm::mix(sample.scale[frameIndex], sample.scale[frameIndex + 1], fParam));
				else
					trackNode->scale = (sample.scale.back());
			}break;
			case kATPath_Weight:
			default:
				break;
			}
		}

		const glm::mat4 previousLocalMatrix = trackNode->localMatrix;
		Transform transform(trackNode->position, trackNode->rotation, trackNode->scale);
		if (trackNode->matrix != glm::mat4(1.0f)) trackNode->localMatrix = trackNode->matrix;
		else trackNode->localMatrix = transform.getMatrix();
		if (previousLocalMatrix != trackNode->localMatrix) animationUpdated = true;
	}

	for (uint32_t rootIndex : nodes_.rootNodeIndices()) {
		updateJoints(rootIndex);
	}
	// 动画会改变节点层级矩阵，必须标脏以保证 BVH 和当前姿态一致。
	if (animationUpdated) invalidateDrawableNodeBvhCache();
}

void AnimatedModel::setAnimationIndex(int animationIndex)
{
	if (animationIndex_ != animationIndex) {
		animationIndex_ = animationIndex;
		setAnimationTime(0);
	}
}

void AnimatedModel::setFrameIndex(uint32_t frameIndex)
{
	frameIndex_ = frameIndex % Skin::kMaxFramesInFlight;
}

std::vector<std::string> AnimatedModel::getAnimationNames() const
{
	std::vector<std::string> vec;
	for (auto ani : animations_) {
		vec.push_back(ani.getName());
	}
	return vec;
}

void AnimatedModel::uploadSkinDescriptorSet2Gpu(std::vector<VkWriteDescriptorSet>& writeParams)
{
	for (auto& skin : skins_) {
		for (uint32_t frameIndex = 0; frameIndex < Skin::kMaxFramesInFlight; ++frameIndex) {
			writeParams.push_back(vks::initializers::writeDescriptorSet(
				skin.descriptorSets[frameIndex], VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, SKELETON_BINDING, &skin.ssbos[frameIndex].descriptor));
		}
	}
	if (skins_.empty()) {
		for (uint32_t frameIndex = 0; frameIndex < Skin::kMaxFramesInFlight; ++frameIndex) {
			writeParams.push_back(vks::initializers::writeDescriptorSet(
				dummySkin_.descriptorSets[frameIndex], VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, SKELETON_BINDING, &dummySkin_.ssbos[frameIndex].descriptor));
		}
	}
}

