#include "MaterialEditor.h"
#include "AnimatedModel.h"
#include "Camera.h"
#include "Material.h"
#include "SceneManager.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
struct Ray
{
	glm::vec3 origin{};
	glm::vec3 direction{};
};

bool buildWorldRayFromScreen(
	float mouseX,
	float mouseY,
	uint32_t viewportWidth,
	uint32_t viewportHeight,
	const glm::mat4& viewProjection,
	Ray& outRay)
{
	if (viewportWidth == 0 || viewportHeight == 0) return false;

	const float ndcX = (2.0f * mouseX / float(viewportWidth)) - 1.0f;
	const float ndcY = (2.0f * mouseY / float(viewportHeight)) - 1.0f;
	const glm::mat4 invViewProjection = glm::inverse(viewProjection);
	if (!std::isfinite(invViewProjection[0][0])) return false;

	const glm::vec4 nearClip(ndcX, ndcY, 0.0f, 1.0f);
	const glm::vec4 farClip(ndcX, ndcY, 1.0f, 1.0f);
	glm::vec4 worldNear = invViewProjection * nearClip;
	glm::vec4 worldFar = invViewProjection * farClip;
	if (std::abs(worldNear.w) <= 1e-6f || std::abs(worldFar.w) <= 1e-6f) return false;
	worldNear /= worldNear.w;
	worldFar /= worldFar.w;

	outRay.origin = glm::vec3(worldNear);
	outRay.direction = glm::normalize(glm::vec3(worldFar - worldNear));
	return glm::length(outRay.direction) > 1e-6f;
}

bool intersectRayAABB(
	const glm::vec3& rayOrigin,
	const glm::vec3& rayDirection,
	const glm::vec3& boxMin,
	const glm::vec3& boxMax,
	float* outEnterT)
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

	if (outEnterT) *outEnterT = std::max(0.0f, tMin);
	return tMax >= 0.0f;
}

bool intersectRayTriangle(
	const glm::vec3& rayOrigin,
	const glm::vec3& rayDirection,
	const glm::vec3& v0,
	const glm::vec3& v1,
	const glm::vec3& v2,
	float& outT)
{
	constexpr float kEpsilon = 1e-7f;
	const glm::vec3 e1 = v1 - v0;
	const glm::vec3 e2 = v2 - v0;
	const glm::vec3 p = glm::cross(rayDirection, e2);
	const float det = glm::dot(e1, p);
	if (std::abs(det) <= kEpsilon) return false;

	const float invDet = 1.0f / det;
	const glm::vec3 s = rayOrigin - v0;
	const float u = invDet * glm::dot(s, p);
	if (u < 0.0f || u > 1.0f) return false;

	const glm::vec3 q = glm::cross(s, e1);
	const float v = invDet * glm::dot(rayDirection, q);
	if (v < 0.0f || (u + v) > 1.0f) return false;

	const float t = invDet * glm::dot(e2, q);
	if (t < 0.0f) return false;
	outT = t;
	return true;
}

const Material* resolvePrimitiveMaterial(const AnimatedModel& model, const Primitive& primitive)
{
	if (primitive.materialIndex >= 0 && primitive.materialIndex < static_cast<int32_t>(model.materials_.size())) {
		const Material* material = model.materials_[primitive.materialIndex].get();
		if (material) return material;
	}
	return model.defaultMaterial_.get();
}
}

void MaterialEditor::clearSelection()
{
	selection_ = {};
}

void MaterialEditor::setStatusMessage(const std::string& status)
{
	selection_.status = status;
}

void MaterialEditor::invalidateIfModelMissing(const std::vector<HAnimatedModel>& sceneModels)
{
	if (!selection_.hasSelection) return;

	const bool modelAlive = std::any_of(sceneModels.begin(), sceneModels.end(), [this](const HAnimatedModel& modelHandle) {
		const AnimatedModel* model = modelHandle.get();
		return model && model->id_ == selection_.modelId;
	});
	if (modelAlive) return;

	selection_ = {};
	selection_.status = "Selection invalid: model removed";
}

void MaterialEditor::invalidateIfMaterialMissing(const SceneManager& sceneManager)
{
	if (!selection_.hasSelection) return;
	if (sceneManager.findMaterial(selection_.materialId)) return;

	selection_ = {};
	selection_.status = "Selection invalid: material removed";
}

bool MaterialEditor::pickFromScreen(
	float mouseX,
	float mouseY,
	uint32_t viewportWidth,
	uint32_t viewportHeight,
	const Camera1& camera,
	const std::vector<HAnimatedModel>& sceneModels)
{
	Ray worldRay{};
	if (!buildWorldRayFromScreen(mouseX, mouseY, viewportWidth, viewportHeight, camera.getViewProjectionMatrix(), worldRay)) {
		selection_ = {};
		selection_.status = "Pick failed: ray build failed";
		return false;
	}

	bool hasHit = false;
	float bestRayT = std::numeric_limits<float>::max();
	MaterialPickSelection bestSelection{};

	std::vector<uint32_t> candidateNodeIndices;
	for (const HAnimatedModel& modelHandle : sceneModels) {
		const AnimatedModel* model = modelHandle.get();
		if (!model) continue;

		const Geometry* geometry = model->geometry_.get();
		if (!geometry) continue;

		if (geometry->cpuVertices.empty() || geometry->cpuIndices.empty()) continue;

		const glm::mat4 modelMatrix = model->rootTransform_;
		const glm::mat4 invModelMatrix = glm::inverse(modelMatrix);
		if (!std::isfinite(invModelMatrix[0][0])) continue;

		const glm::vec3 localRayOrigin = glm::vec3(invModelMatrix * glm::vec4(worldRay.origin, 1.0f));
		const glm::vec3 localRayDirection = glm::vec3(invModelMatrix * glm::vec4(worldRay.direction, 0.0f));
		if (glm::length(localRayDirection) <= 1e-6f) continue;

		model->queryRayCandidateDrawableNodeIndices(localRayOrigin, localRayDirection, candidateNodeIndices);
		if (candidateNodeIndices.empty()) {
			const auto& allNodes = model->nodes_.nodes();
			candidateNodeIndices.reserve(allNodes.size());
			for (uint32_t nodeIndex = 0; nodeIndex < static_cast<uint32_t>(allNodes.size()); ++nodeIndex) {
				const AnimatedModelNode& node = allNodes[nodeIndex];
				bool hasDrawablePrimitive = false;
				for (const Primitive& primitive : node.mesh.primitives) {
					if (primitive.indexCount > 0) {
						hasDrawablePrimitive = true;
						break;
					}
				}
				if (hasDrawablePrimitive) candidateNodeIndices.push_back(nodeIndex);
			}
		}
		for (uint32_t nodeIndex : candidateNodeIndices) {
			const AnimatedModelNode* node = model->nodes_.tryGetNode(nodeIndex);
			if (!node) continue;

			const glm::mat4 nodeMatrix = model->nodes_.getWorldMatrix(nodeIndex);
			for (size_t primitiveIdx = 0; primitiveIdx < node->mesh.primitives.size(); ++primitiveIdx) {
				const Primitive& primitive = node->mesh.primitives[primitiveIdx];
				if (primitive.indexCount == 0 || !primitive.bbox) continue;

				const BoundingBox primitiveWorldInModel = primitive.bbox.transform(nodeMatrix);
				float aabbEnterT = 0.0f;
				if (!intersectRayAABB(localRayOrigin, localRayDirection, primitiveWorldInModel.min, primitiveWorldInModel.max, &aabbEnterT)) continue;

				const Material* material = resolvePrimitiveMaterial(*model, primitive);
				if (!material) continue;

				bool hitPrimitive = false;
				bool usedTrianglePrecision = false;
				bool usedSkinFallback = false;
				float hitT = aabbEnterT;
				if (!model->hasSkin()) {
					const uint32_t primitiveBegin = primitive.firstIndex;
					const uint32_t primitiveEnd = primitive.firstIndex + primitive.indexCount;
					if (primitiveEnd > geometry->cpuIndices.size()) continue;

					float bestTriT = std::numeric_limits<float>::max();
					for (uint32_t index = primitiveBegin; index + 2 < primitiveEnd; index += 3) {
						const uint32_t i0 = geometry->cpuIndices[index + 0];
						const uint32_t i1 = geometry->cpuIndices[index + 1];
						const uint32_t i2 = geometry->cpuIndices[index + 2];
						if (i0 >= geometry->cpuVertices.size() || i1 >= geometry->cpuVertices.size() || i2 >= geometry->cpuVertices.size()) continue;

						const glm::vec3 v0 = glm::vec3(nodeMatrix * glm::vec4(geometry->cpuVertices[i0].pos, 1.0f));
						const glm::vec3 v1 = glm::vec3(nodeMatrix * glm::vec4(geometry->cpuVertices[i1].pos, 1.0f));
						const glm::vec3 v2 = glm::vec3(nodeMatrix * glm::vec4(geometry->cpuVertices[i2].pos, 1.0f));
						float triT = 0.0f;
						if (!intersectRayTriangle(localRayOrigin, localRayDirection, v0, v1, v2, triT)) continue;
						if (triT < bestTriT) bestTriT = triT;
					}

					if (bestTriT < std::numeric_limits<float>::max()) {
						hitPrimitive = true;
						hitT = bestTriT;
						usedTrianglePrecision = true;
					}
				}
				else {
					hitPrimitive = true;
					usedSkinFallback = true;
				}
				if (!hitPrimitive) continue;

				const glm::vec3 localHitPoint = localRayOrigin + localRayDirection * hitT;
				const glm::vec3 worldHitPoint = glm::vec3(modelMatrix * glm::vec4(localHitPoint, 1.0f));
				const float worldRayT = glm::dot(worldHitPoint - worldRay.origin, worldRay.direction);
				if (worldRayT < 0.0f) continue;
				if (worldRayT >= bestRayT) continue;
				bestRayT = worldRayT;

				hasHit = true;
				bestSelection = {};
				bestSelection.hasSelection = true;
				bestSelection.usedTrianglePrecision = usedTrianglePrecision;
				bestSelection.usedSkinFallback = usedSkinFallback;
				bestSelection.hitDistance = worldRayT;
				bestSelection.modelId = model->id_;
				bestSelection.materialId = material->properties.id;
				bestSelection.nodeIndex = static_cast<int>(nodeIndex);
				bestSelection.primitiveIndex = static_cast<int>(primitiveIdx);
				bestSelection.primitiveMaterialIndex = primitive.materialIndex;
				bestSelection.modelName = model->debugName_;
				bestSelection.materialName = material->name;
				bestSelection.status = usedSkinFallback ? "Hit (skinned AABB fallback)" : "Hit (triangle precise)";
			}
		}
	}

	if (!hasHit) {
		selection_ = {};
		selection_.status = "No editable material hit";
		return false;
	}

	selection_ = bestSelection;
	return true;
}

bool MaterialEditor::applySelectedMaterialProperties(SceneManager& sceneManager, const MaterialProperties& properties, bool& outAlphaModeChanged)
{
	outAlphaModeChanged = false;
	Material* material = resolveSelectedMaterial(sceneManager);
	if (!material) {
		invalidateIfMaterialMissing(sceneManager);
		return false;
	}

	const int oldAlphaMode = material->properties.params.u_AlphaMode;
	material->setProperties(properties);
	material->uploadParams2Gpu();
	outAlphaModeChanged = (oldAlphaMode != material->properties.params.u_AlphaMode);
	selection_.materialName = material->name;
	return true;
}

Material* MaterialEditor::resolveSelectedMaterial(SceneManager& sceneManager) const
{
	if (!selection_.hasSelection) return nullptr;
	return sceneManager.findMaterial(selection_.materialId);
}

const Material* MaterialEditor::resolveSelectedMaterial(const SceneManager& sceneManager) const
{
	if (!selection_.hasSelection) return nullptr;
	return sceneManager.findMaterial(selection_.materialId);
}
