#include "SceneManager.h"
#include "AnimatedModel.h"
#include "ResourceUuid.h"
#include <algorithm>
#include <cassert>
#include <functional>

namespace
{
uint64_t getBufferDeviceAddress(VkDevice device, VkBuffer buffer)
{
	if (!device || !buffer) return 0;
	VkBufferDeviceAddressInfo addressInfo{ VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO };
	addressInfo.buffer = buffer;
	return vkGetBufferDeviceAddress(device, &addressInfo);
}

const Material* resolvePrimitiveMaterial(const AnimatedModel& model, const Primitive& primitive)
{
	const Material* material = nullptr;
	if (primitive.materialIndex >= 0 && primitive.materialIndex < int32_t(model.materials_.size())) {
		material = model.materials_[primitive.materialIndex].get();
	}
	if (!material) material = model.defaultMaterial_.get();
	return material;
}

uint32_t resolveMaterialArrayIndex(const MaterialArray& materialArray, const Material* material)
{
	if (!material) return 0;
	const auto& materials = materialArray.materials();
	for (uint32_t i = 0; i < materials.size(); ++i) {
		if (materials[i].properties.id == material->properties.id) return i;
	}
	return 0;
}

glm::vec4 computeSphereFromLocalBBox(const BoundingBox& localBBox)
{
	if (!localBBox) return glm::vec4(0.0f);
	const glm::vec3 center = localBBox.center();
	const float radius = glm::distance(localBBox.max, center);
	return glm::vec4(center, radius);
}

enum class GdrQueueType
{
	Opaque,
	Cutout,
	Transmission,
	Transparent,
};

GdrQueueType classifyGdrQueue(const Material& material)
{
	if (material.properties.params.isFeatureEnabled(MTL_TEX_TRANSMISSION_BINDING)) return GdrQueueType::Transmission;
	if (material.properties.params.u_AlphaMode == ALPHAMODE_MASK) return GdrQueueType::Cutout;
	if (material.properties.params.u_AlphaMode == ALPHAMODE_OPAQUE) return GdrQueueType::Opaque;
	return GdrQueueType::Transparent;
}

void appendGpuEntriesByNode(
	const AnimatedModel& model,
	const MaterialArray& materialArray,
	uint32_t nodeIndex,
	const glm::mat4& rootTransform,
	const uint64_t vbAddress,
	const uint64_t ibAddress,
	const uint32_t vertexStride,
	GdrQueueType queueType,
	std::vector<PrimitiveGpu>* primitivesOut,
	std::vector<InstanceGpu>* instancesOut)
{
	const AnimatedModelNode* node = model.nodes_.tryGetNode(nodeIndex);
	if (!node) return;

	const glm::mat4 modelMatrix = rootTransform * model.nodes_.getWorldMatrix(nodeIndex);
	const glm::mat4 normalMatrix = glm::transpose(glm::inverse(modelMatrix));

	for (const Primitive& primitive : node->mesh.primitives) {
		if (primitive.indexCount == 0) continue;

		const Material* material = resolvePrimitiveMaterial(model, primitive);
		if (!material) continue;
		if (classifyGdrQueue(*material) != queueType) continue;

		PrimitiveGpu primitiveGpu{};
		primitiveGpu.vertexBufferAddress = vbAddress;
		primitiveGpu.indexBufferAddress = ibAddress;
		primitiveGpu.vertexStride = vertexStride;
		primitiveGpu.indexStride = sizeof(uint32_t);
		primitiveGpu.vertexStart = 0;
		primitiveGpu.indexStart = primitive.firstIndex;
		primitiveGpu.vertexCount = primitive.indexCount;
		primitiveGpu.indexCount = primitive.indexCount;
		primitiveGpu.materialIndex = resolveMaterialArrayIndex(materialArray, material);
		primitiveGpu.flags = model.hasSkin() ? 1u : 0u;
		primitiveGpu.sphereBounds = computeSphereFromLocalBBox(primitive.bbox);

		uint32_t primitiveIndex = 0;
		if (primitivesOut) {
			primitiveIndex = static_cast<uint32_t>(primitivesOut->size());
			primitivesOut->push_back(primitiveGpu);
		}
		else if (instancesOut) {
			primitiveIndex = static_cast<uint32_t>(instancesOut->size());
		}

		if (instancesOut) {
			InstanceGpu instance{};
			instance.model = modelMatrix;
			instance.normal = normalMatrix;
			instance.primitiveIndex = primitiveIndex;
			instance.materialIndex = primitiveGpu.materialIndex;
			instance.instanceFlags = primitiveGpu.flags;
			instance.objectId = primitiveIndex;
			instancesOut->push_back(instance);
		}
	}

	for (uint32_t childIndex : node->childrenIndices) {
		appendGpuEntriesByNode(
			model,
			materialArray,
			childIndex,
			rootTransform,
			vbAddress,
			ibAddress,
			vertexStride,
			queueType,
			primitivesOut,
			instancesOut);
	}
}
}

uint32_t TextureArray::append(std::vector<vks::Texture2D>&& textures)
{
	const uint32_t offset = static_cast<uint32_t>(textures_.size());
	if (textures.empty()) return offset;

	textures_.reserve(textures_.size() + textures.size());
	for (auto& texture : textures) {
		textures_.push_back(std::move(texture));
	}
	return offset;
}

bool TextureArray::eraseById(const gltfviewer::Uuid& id)
{
	const auto it = std::find_if(textures_.begin(), textures_.end(), [&](const vks::Texture2D& texture) {
		return texture.id == id;
	});
	if (it == textures_.end()) return false;
	it->destroy();
	textures_.erase(it);
	return true;
}

void TextureArray::erase(uint32_t offset, uint32_t count)
{
	if (count == 0 || offset >= textures_.size()) return;

	const uint32_t end = std::min<uint32_t>(offset + count, static_cast<uint32_t>(textures_.size()));
	for (uint32_t i = offset; i < end; ++i) {
		textures_[i].destroy();
	}
	textures_.erase(textures_.begin() + offset, textures_.begin() + end);
}

void TextureArray::clear()
{
	for (auto& texture : textures_) {
		texture.destroy();
	}
	textures_.clear();
}

const vks::Texture2D* TextureArray::tryGet(uint32_t index) const
{
	if (index >= textures_.size()) return nullptr;
	return &textures_[index];
}

vks::Texture2D* TextureArray::tryGet(uint32_t index)
{
	if (index >= textures_.size()) return nullptr;
	return &textures_[index];
}

std::vector<vks::Texture2D>& TextureArray::textures()
{
	return textures_;
}

const std::vector<vks::Texture2D>& TextureArray::textures() const
{
	return textures_;
}

uint32_t TextureArray::size() const
{
	return static_cast<uint32_t>(textures_.size());
}

uint32_t MaterialArray::append(std::vector<Material>&& materials)
{
	const uint32_t offset = static_cast<uint32_t>(materials_.size());
	if (materials.empty()) return offset;

	materials_.reserve(materials_.size() + materials.size());
	for (auto& material : materials) {
		materials_.push_back(std::move(material));
	}
	return offset;
}

bool MaterialArray::eraseById(const gltfviewer::Uuid& id)
{
	const auto it = std::find_if(materials_.begin(), materials_.end(), [&](const Material& material) {
		return material.properties.id == id;
	});
	if (it == materials_.end()) return false;
	it->dispose();
	materials_.erase(it);
	return true;
}

void MaterialArray::erase(uint32_t offset, uint32_t count)
{
	if (count == 0 || offset >= materials_.size()) return;

	const uint32_t end = std::min<uint32_t>(offset + count, static_cast<uint32_t>(materials_.size()));
	for (uint32_t i = offset; i < end; ++i) {
		materials_[i].dispose();
	}
	materials_.erase(materials_.begin() + offset, materials_.begin() + end);
}

void MaterialArray::clear()
{
	for (auto& material : materials_) {
		material.dispose();
	}
	materials_.clear();
}

const Material* MaterialArray::tryGet(uint32_t index) const
{
	if (index >= materials_.size()) return nullptr;
	return &materials_[index];
}

const Material& MaterialArray::at(uint32_t index) const
{
	assert(index < materials_.size());
	return materials_[index];
}

std::vector<Material>& MaterialArray::materials()
{
	return materials_;
}

const std::vector<Material>& MaterialArray::materials() const
{
	return materials_;
}

uint32_t MaterialArray::size() const
{
	return static_cast<uint32_t>(materials_.size());
}

void MaterialArray::uploadDescriptorSet2GpuForModel(const AnimatedModel& model, std::vector<VkWriteDescriptorSet>& writeParams) const
{
	std::array<const VkDescriptorBufferInfo*, gltfviewer::kMaxFramesInFlight> skeletonDescriptors{};
	if (!model.skins_.empty()) {
		const Skin& skin = model.skins_[0];
		for (uint32_t frameIndex = 0; frameIndex < gltfviewer::kMaxFramesInFlight; ++frameIndex) {
			skeletonDescriptors[frameIndex] = &skin.ssbos[frameIndex].descriptor;
		}
	} else {
		for (uint32_t frameIndex = 0; frameIndex < gltfviewer::kMaxFramesInFlight; ++frameIndex) {
			skeletonDescriptors[frameIndex] = &model.dummySkin_.ssbos[frameIndex].descriptor;
		}
	}

	for (const HMaterial& materialHandle : model.materials_) {
		const Material* material = materialHandle.get();
		if (!material) continue;
		material->uploadDescriptorSet2Gpu(model.textures_, skeletonDescriptors, writeParams);
	}
}

void MeshArray::setDevice(VkDevice device)
{
	device_ = device;
}

uint32_t MeshArray::append(Geometry&& geometry)
{
	const uint32_t index = static_cast<uint32_t>(geometries_.size());
	geometries_.push_back(std::move(geometry));
	return index;
}

bool MeshArray::eraseById(const gltfviewer::Uuid& id)
{
	const auto it = std::find_if(geometries_.begin(), geometries_.end(), [&](const Geometry& geometry) {
		return geometry.id == id;
	});
	if (it == geometries_.end()) return false;
	if (device_) it->destroy(device_);
	geometries_.erase(it);
	return true;
}

void MeshArray::erase(uint32_t index)
{
	if (index >= geometries_.size()) return;
	if (device_) geometries_[index].destroy(device_);
	geometries_.erase(geometries_.begin() + index);
}

void MeshArray::clear()
{
	if (device_) {
		for (auto& geometry : geometries_) {
			geometry.destroy(device_);
		}
	}
	geometries_.clear();
}

const Geometry* MeshArray::tryGet(uint32_t index) const
{
	if (index >= geometries_.size()) return nullptr;
	return &geometries_[index];
}

Geometry* MeshArray::tryGet(uint32_t index)
{
	if (index >= geometries_.size()) return nullptr;
	return &geometries_[index];
}

std::vector<Geometry>& MeshArray::geometries()
{
	return geometries_;
}

const std::vector<Geometry>& MeshArray::geometries() const
{
	return geometries_;
}

uint32_t MeshArray::size() const
{
	return static_cast<uint32_t>(geometries_.size());
}

void SceneManager::setDevice(VkDevice device)
{
	device_ = device;
	meshArray_.setDevice(device);
}

void SceneManager::setModelCreateContext(vks::VulkanDevice* vulkanDevice, VkDescriptorPool descriptorPool, VkQueue queue)
{
	vulkanDevice_ = vulkanDevice;
	descriptorPool_ = descriptorPool;
	queue_ = queue;
}

HAnimatedModel SceneManager::createModel(const std::string& debugName)
{
	if (!vulkanDevice_ || descriptorPool_ == VK_NULL_HANDLE || queue_ == VK_NULL_HANDLE) return HAnimatedModel();

	auto model = std::make_shared<AnimatedModel>(vulkanDevice_, descriptorPool_, queue_);
	model->id_ = createResourceUuid();
	model->debugName_ = debugName;
	model->rootTransform_ = glm::mat4(1.0f);
	HAnimatedModel modelHandle(this, model->id_);

	models_.push_back(std::move(model));
	return modelHandle;
}

void SceneManager::retireModel(const HAnimatedModel& modelHandle, uint32_t currentFrameIndex)
{
	const auto it = std::find_if(models_.begin(), models_.end(), [&](const std::shared_ptr<AnimatedModel>& rec) {
		return rec && rec->id_ == modelHandle.id();
	});
	if (it == models_.end()) return;

	RetiredModelRecord record{};
	record.model = *it;
	collectModelResourceIds(*record.model, record);
	clearModelBinding(*record.model);

	const uint32_t retireFrameIndex = currentFrameIndex % gltfviewer::kMaxFramesInFlight;
	deferredDestroyedModelsByFrame_[retireFrameIndex].push_back(std::move(record));
	models_.erase(it);
	gdrStaticDirty_ = true;
}

void SceneManager::collectRetiredModels(uint32_t frameIndex)
{
	if (frameIndex >= deferredDestroyedModelsByFrame_.size()) return;
	auto& bucket = deferredDestroyedModelsByFrame_[frameIndex];
	bool deletedResources = false;
	for (auto& record : bucket) {
		if (record.model) {
			record.model->destroy();
			record.model.reset();
		}
		if (!record.geometryId.empty()) {
			deletedResources |= meshArray_.eraseById(record.geometryId);
		}
		for (const auto& materialId : record.materialIds) {
			deletedResources |= materialArray_.eraseById(materialId);
		}
		for (const auto& textureId : record.textureIds) {
			deletedResources |= textureArray_.eraseById(textureId);
		}
	}
	bucket.clear();
	if (deletedResources) gdrStaticDirty_ = true;
}

void SceneManager::collectAllRetiredModels()
{
	for (uint32_t frameIndex = 0; frameIndex < deferredDestroyedModelsByFrame_.size(); ++frameIndex) {
		collectRetiredModels(frameIndex);
	}
}

void SceneManager::clearModels()
{
	collectAllRetiredModels();
	for (auto& model : models_) {
		if (!model) continue;
		removeModel(*model);
		model->destroy();
		model.reset();
	}
	models_.clear();
}

const std::string* SceneManager::tryGetModelDebugName(const HAnimatedModel& modelHandle) const
{
	const AnimatedModel* model = findModel(modelHandle.id());
	if (!model) return nullptr;
	return &model->debugName_;
}

bool SceneManager::registerModelResources(
	AnimatedModel& model,
	std::vector<Material>&& materials,
	std::vector<vks::Texture2D>&& textures,
	Geometry&& geometry,
	uint32_t localDefaultMaterialIndex)
{
	removeModel(model);

	const uint32_t textureOffset = textureArray_.size();
	const uint32_t textureCount = static_cast<uint32_t>(textures.size());
	const uint32_t materialOffset = materialArray_.size();
	const uint32_t materialCount = static_cast<uint32_t>(materials.size());
	const uint32_t geometryIndex = meshArray_.append(std::move(geometry));
	textureArray_.append(std::move(textures));
	materialArray_.append(std::move(materials));
	assignModelResources(model, textureOffset, textureCount, materialOffset, materialCount, geometryIndex, localDefaultMaterialIndex);
	gdrStaticDirty_ = true;
	return true;
}

void SceneManager::removeModel(AnimatedModel& model)
{
	if (model.geometry_) meshArray_.eraseById(model.geometry_.id());
	for (const auto& materialHandle : model.materials_) {
		if (!materialHandle) continue;
		materialArray_.eraseById(materialHandle.id());
	}
	for (const auto& textureHandle : model.textures_) {
		if (!textureHandle) continue;
		textureArray_.eraseById(textureHandle.id());
	}
	clearModelBinding(model);
}

void SceneManager::clear()
{
	clearModels();
	meshArray_.clear();
	materialArray_.clear();
	textureArray_.clear();
	gdrStaticDirty_ = true;
}

TextureArray& SceneManager::textureArray()
{
	return textureArray_;
}

MaterialArray& SceneManager::materialArray()
{
	return materialArray_;
}

MeshArray& SceneManager::meshArray()
{
	return meshArray_;
}

bool SceneManager::consumeGdrStaticDirty()
{
	const bool dirty = gdrStaticDirty_;
	gdrStaticDirty_ = false;
	return dirty;
}

void SceneManager::markGdrStaticDirty()
{
	gdrStaticDirty_ = true;
}

const TextureArray& SceneManager::textureArray() const
{
	return textureArray_;
}

const MaterialArray& SceneManager::materialArray() const
{
	return materialArray_;
}

const MeshArray& SceneManager::meshArray() const
{
	return meshArray_;
}

void SceneManager::buildPrimitiveGpuArray(const std::vector<HAnimatedModel>& models, std::vector<PrimitiveGpu>& outPrimitives) const
{
	outPrimitives.clear();
	for (const auto& modelHandle : models) {
		const AnimatedModel* model = modelHandle.get();
		if (!model) continue;
		if (model->hasSkin()) continue;

		const Geometry* geometry = model->geometry_.get();
		if (!geometry) continue;
		if (!geometry->vertexBuffer.buffer || !geometry->indexBuffer.buffer) continue;

		const uint64_t vbAddress = getBufferDeviceAddress(device_, geometry->vertexBuffer.buffer);
		const uint64_t ibAddress = getBufferDeviceAddress(device_, geometry->indexBuffer.buffer);
		if (vbAddress == 0 || ibAddress == 0) continue;

		for (uint32_t rootIndex : model->nodes_.rootNodeIndices()) {
			appendGpuEntriesByNode(
				*model,
				materialArray_,
				rootIndex,
				model->rootTransform_,
				vbAddress,
				ibAddress,
				sizeof(Vertex),
				GdrQueueType::Opaque,
				&outPrimitives,
				nullptr);
		}
	}
}

void SceneManager::buildPrimitiveGpuArrayAll(const std::vector<HAnimatedModel>& models, std::vector<PrimitiveGpu>& outPrimitives) const
{
	outPrimitives.clear();
	const std::array<GdrQueueType, 4> queueTypes = {
		GdrQueueType::Opaque,
		GdrQueueType::Cutout,
		GdrQueueType::Transmission,
		GdrQueueType::Transparent,
	};
	for (GdrQueueType queueType : queueTypes) {
		for (const auto& modelHandle : models) {
			const AnimatedModel* model = modelHandle.get();
			if (!model) continue;
			if (model->hasSkin()) continue;

			const Geometry* geometry = model->geometry_.get();
			if (!geometry) continue;
			if (!geometry->vertexBuffer.buffer || !geometry->indexBuffer.buffer) continue;

			const uint64_t vbAddress = getBufferDeviceAddress(device_, geometry->vertexBuffer.buffer);
			const uint64_t ibAddress = getBufferDeviceAddress(device_, geometry->indexBuffer.buffer);
			if (vbAddress == 0 || ibAddress == 0) continue;

			for (uint32_t rootIndex : model->nodes_.rootNodeIndices()) {
				appendGpuEntriesByNode(
					*model,
					materialArray_,
					rootIndex,
					model->rootTransform_,
					vbAddress,
					ibAddress,
					sizeof(Vertex),
					queueType,
					&outPrimitives,
					nullptr);
			}
		}
	}
}

namespace
{
uint32_t countGpuEntriesByNode(
	const AnimatedModel& model,
	const MaterialArray& materialArray,
	uint32_t nodeIndex,
	GdrQueueType queueType)
{
	const AnimatedModelNode* node = model.nodes_.tryGetNode(nodeIndex);
	if (!node) return 0u;

	uint32_t count = 0u;
	for (const Primitive& primitive : node->mesh.primitives) {
		if (primitive.indexCount == 0) continue;
		const Material* material = resolvePrimitiveMaterial(model, primitive);
		if (!material) continue;
		if (classifyGdrQueue(*material) != queueType) continue;
		++count;
	}

	for (uint32_t childIndex : node->childrenIndices) {
		count += countGpuEntriesByNode(model, materialArray, childIndex, queueType);
	}
	return count;
}

uint32_t countGpuEntriesForQueue(const std::vector<HAnimatedModel>& models, const MaterialArray& materialArray, GdrQueueType queueType)
{
	uint32_t totalCount = 0u;
	for (const auto& modelHandle : models) {
		const AnimatedModel* model = modelHandle.get();
		if (!model) continue;
		if (model->hasSkin()) continue;

		const Geometry* geometry = model->geometry_.get();
		if (!geometry) continue;
		if (!geometry->vertexBuffer.buffer || !geometry->indexBuffer.buffer) continue;

		for (uint32_t rootIndex : model->nodes_.rootNodeIndices()) {
			totalCount += countGpuEntriesByNode(*model, materialArray, rootIndex, queueType);
		}
	}
	return totalCount;
}

void appendShadowGpuInstancesForQueue(
	const std::vector<HAnimatedModel>& models,
	const MaterialArray& materialArray,
	VkDevice device,
	GdrQueueType queueType,
	uint32_t primitiveIndexBase,
	std::vector<InstanceGpu>& outInstances)
{
	uint32_t primitiveIndexCursor = primitiveIndexBase;
	for (const auto& modelHandle : models) {
		const AnimatedModel* model = modelHandle.get();
		if (!model) continue;
		if (model->hasSkin()) continue;

		const Geometry* geometry = model->geometry_.get();
		if (!geometry) continue;
		if (!geometry->vertexBuffer.buffer || !geometry->indexBuffer.buffer) continue;
		if (getBufferDeviceAddress(device, geometry->vertexBuffer.buffer) == 0) continue;
		if (getBufferDeviceAddress(device, geometry->indexBuffer.buffer) == 0) continue;

		for (uint32_t rootIndex : model->nodes_.rootNodeIndices()) {
			std::function<void(uint32_t)> appendNode = [&](uint32_t curNodeIndex) {
				const AnimatedModelNode* curNode = model->nodes_.tryGetNode(curNodeIndex);
				if (!curNode) return;

				const glm::mat4 curModelMatrix = model->rootTransform_ * model->nodes_.getWorldMatrix(curNodeIndex);
				const glm::mat4 curNormalMatrix = glm::transpose(glm::inverse(curModelMatrix));
				for (const Primitive& primitive : curNode->mesh.primitives) {
					if (primitive.indexCount == 0) continue;
					const Material* material = resolvePrimitiveMaterial(*model, primitive);
					if (!material) continue;
					if (classifyGdrQueue(*material) != queueType) continue;

					InstanceGpu instance{};
					instance.model = curModelMatrix;
					instance.normal = curNormalMatrix;
					instance.primitiveIndex = primitiveIndexCursor++;
					instance.materialIndex = resolveMaterialArrayIndex(materialArray, material);
					instance.instanceFlags = 0u;
					instance.objectId = instance.primitiveIndex;
					outInstances.push_back(instance);
				}
				for (uint32_t childIndex : curNode->childrenIndices) {
					appendNode(childIndex);
				}
			};
			appendNode(rootIndex);
		}
	}
}

}

void SceneManager::buildInstanceGpuArrayOpaque(const std::vector<HAnimatedModel>& models, std::vector<InstanceGpu>& outInstances) const
{
	outInstances.clear();
	for (const auto& modelHandle : models) {
		const AnimatedModel* model = modelHandle.get();
		if (!model) continue;
		if (model->hasSkin()) continue;

		const Geometry* geometry = model->geometry_.get();
		if (!geometry) continue;
		if (!geometry->vertexBuffer.buffer || !geometry->indexBuffer.buffer) continue;

		const uint64_t vbAddress = getBufferDeviceAddress(device_, geometry->vertexBuffer.buffer);
		const uint64_t ibAddress = getBufferDeviceAddress(device_, geometry->indexBuffer.buffer);
		if (vbAddress == 0 || ibAddress == 0) continue;

		for (uint32_t rootIndex : model->nodes_.rootNodeIndices()) {
			appendGpuEntriesByNode(
				*model,
				materialArray_,
				rootIndex,
				model->rootTransform_,
				vbAddress,
				ibAddress,
				sizeof(Vertex),
				GdrQueueType::Opaque,
				nullptr,
				&outInstances);
		}
	}
}

void SceneManager::buildShadowInstanceGpuArrayOpaque(const std::vector<HAnimatedModel>& models, std::vector<InstanceGpu>& outInstances) const
{
	buildInstanceGpuArrayOpaque(models, outInstances);
}

void SceneManager::buildShadowInstanceGpuArrayCutout(const std::vector<HAnimatedModel>& models, std::vector<InstanceGpu>& outInstances) const
{
	outInstances.clear();
	const uint32_t primitiveIndexBase = countGpuEntriesForQueue(models, materialArray_, GdrQueueType::Opaque);
	appendShadowGpuInstancesForQueue(models, materialArray_, device_, GdrQueueType::Cutout, primitiveIndexBase, outInstances);
}

void SceneManager::buildInstanceGpuArrayAll(const std::vector<HAnimatedModel>& models, std::vector<InstanceGpu>& outInstances, uint32_t* outOpaqueCount, uint32_t* outCutoutCount, uint32_t* outTransmissionCount, uint32_t* outTransparentCount) const
{
	outInstances.clear();
	if (outOpaqueCount) *outOpaqueCount = 0;
	if (outCutoutCount) *outCutoutCount = 0;
	if (outTransmissionCount) *outTransmissionCount = 0;
	if (outTransparentCount) *outTransparentCount = 0;

	const std::array<GdrQueueType, 4> queueTypes = {
		GdrQueueType::Opaque,
		GdrQueueType::Cutout,
		GdrQueueType::Transmission,
		GdrQueueType::Transparent,
	};
	for (GdrQueueType queueType : queueTypes) {
		for (const auto& modelHandle : models) {
			const AnimatedModel* model = modelHandle.get();
			if (!model) continue;
			if (model->hasSkin()) continue;

			const Geometry* geometry = model->geometry_.get();
			if (!geometry) continue;
			if (!geometry->vertexBuffer.buffer || !geometry->indexBuffer.buffer) continue;

			const uint64_t vbAddress = getBufferDeviceAddress(device_, geometry->vertexBuffer.buffer);
			const uint64_t ibAddress = getBufferDeviceAddress(device_, geometry->indexBuffer.buffer);
			if (vbAddress == 0 || ibAddress == 0) continue;

			for (uint32_t rootIndex : model->nodes_.rootNodeIndices()) {
				appendGpuEntriesByNode(
					*model,
					materialArray_,
					rootIndex,
					model->rootTransform_,
					vbAddress,
					ibAddress,
					sizeof(Vertex),
					queueType,
					nullptr,
					&outInstances);
			}
		}
		if (queueType == GdrQueueType::Opaque && outOpaqueCount) {
			*outOpaqueCount = static_cast<uint32_t>(outInstances.size());
		}
		if (queueType == GdrQueueType::Cutout && outCutoutCount) {
			const uint32_t opaqueCount = outOpaqueCount ? *outOpaqueCount : 0u;
			const uint32_t safeBase = std::min<uint32_t>(opaqueCount, static_cast<uint32_t>(outInstances.size()));
			*outCutoutCount = static_cast<uint32_t>(outInstances.size()) - safeBase;
		}
		if (queueType == GdrQueueType::Transmission && outTransmissionCount) {
			const uint32_t opaqueCount = outOpaqueCount ? *outOpaqueCount : 0u;
			const uint32_t cutoutCount = outCutoutCount ? *outCutoutCount : 0u;
			const uint32_t safeBase = std::min<uint32_t>(opaqueCount + cutoutCount, static_cast<uint32_t>(outInstances.size()));
			*outTransmissionCount = static_cast<uint32_t>(outInstances.size()) - safeBase;
		}
		if (queueType == GdrQueueType::Transparent && outTransparentCount) {
			const uint32_t opaqueCount = outOpaqueCount ? *outOpaqueCount : 0u;
			const uint32_t cutoutCount = outCutoutCount ? *outCutoutCount : 0u;
			const uint32_t transmissionCount = outTransmissionCount ? *outTransmissionCount : 0u;
			const uint32_t safeBase = std::min<uint32_t>(opaqueCount + cutoutCount + transmissionCount, static_cast<uint32_t>(outInstances.size()));
			*outTransparentCount = static_cast<uint32_t>(outInstances.size()) - safeBase;
		}
	}
}

void SceneManager::assignModelResources(
	AnimatedModel& model,
	uint32_t textureOffset,
	uint32_t textureCount,
	uint32_t materialOffset,
	uint32_t materialCount,
	uint32_t geometryIndex,
	uint32_t localDefaultMaterialIndex)
{
	model.geometry_.reset();
	const Geometry* geometry = meshArray_.tryGet(geometryIndex);
	if (geometry) {
		model.geometry_.assign(this, geometry->id);
	}

	model.textures_.clear();
	model.textures_.reserve(textureCount);
	for (uint32_t i = 0; i < textureCount; ++i) {
		const vks::Texture2D* texture = textureArray_.tryGet(textureOffset + i);
		if (!texture) continue;
		model.textures_.emplace_back(this, texture->id);
	}

	model.materials_.clear();
	model.materials_.reserve(materialCount);
	for (uint32_t i = 0; i < materialCount; ++i) {
		const Material* material = materialArray_.tryGet(materialOffset + i);
		if (!material) continue;
		model.materials_.emplace_back(this, material->properties.id);
	}

	model.defaultMaterial_.reset();
	const uint32_t safeLocalDefaultIndex = materialCount > 0 ? std::min(localDefaultMaterialIndex, materialCount - 1u) : 0u;
	const Material* defaultMaterial = materialArray_.tryGet(materialOffset + safeLocalDefaultIndex);
	if (defaultMaterial) {
		model.defaultMaterial_.assign(this, defaultMaterial->properties.id);
	}
}

void SceneManager::collectModelResourceIds(const AnimatedModel& model, RetiredModelRecord& record) const
{
	record.geometryId = model.geometry_ ? model.geometry_.id() : gltfviewer::Uuid{};

	record.materialIds.clear();
	record.materialIds.reserve(model.materials_.size());
	for (const auto& materialHandle : model.materials_) {
		if (!materialHandle) continue;
		record.materialIds.push_back(materialHandle.id());
	}

	record.textureIds.clear();
	record.textureIds.reserve(model.textures_.size());
	for (const auto& textureHandle : model.textures_) {
		if (!textureHandle) continue;
		record.textureIds.push_back(textureHandle.id());
	}
}

void SceneManager::clearModelBinding(AnimatedModel& model) const
{
	model.geometry_.reset();
	model.textures_.clear();
	model.materials_.clear();
	model.defaultMaterial_.reset();
}

AnimatedModel* SceneManager::findModel(const gltfviewer::Uuid& id)
{
	const auto it = std::find_if(models_.begin(), models_.end(), [&](const std::shared_ptr<AnimatedModel>& model) {
		return model && model->id_ == id;
	});
	return (it == models_.end()) ? nullptr : it->get();
}

const AnimatedModel* SceneManager::findModel(const gltfviewer::Uuid& id) const
{
	const auto it = std::find_if(models_.begin(), models_.end(), [&](const std::shared_ptr<AnimatedModel>& model) {
		return model && model->id_ == id;
	});
	return (it == models_.end()) ? nullptr : it->get();
}

vks::Texture2D* SceneManager::findTexture(const gltfviewer::Uuid& id)
{
	for (auto& texture : textureArray_.textures()) {
		if (texture.id == id) return &texture;
	}
	return nullptr;
}

const vks::Texture2D* SceneManager::findTexture(const gltfviewer::Uuid& id) const
{
	for (const auto& texture : textureArray_.textures()) {
		if (texture.id == id) return &texture;
	}
	return nullptr;
}

Material* SceneManager::findMaterial(const gltfviewer::Uuid& id)
{
	for (auto& material : materialArray_.materials()) {
		if (material.properties.id == id) return &material;
	}
	return nullptr;
}

const Material* SceneManager::findMaterial(const gltfviewer::Uuid& id) const
{
	for (const auto& material : materialArray_.materials()) {
		if (material.properties.id == id) return &material;
	}
	return nullptr;
}

Geometry* SceneManager::findGeometry(const gltfviewer::Uuid& id)
{
	for (auto& geometry : meshArray_.geometries()) {
		if (geometry.id == id) return &geometry;
	}
	return nullptr;
}

const Geometry* SceneManager::findGeometry(const gltfviewer::Uuid& id) const
{
	for (const auto& geometry : meshArray_.geometries()) {
		if (geometry.id == id) return &geometry;
	}
	return nullptr;
}
