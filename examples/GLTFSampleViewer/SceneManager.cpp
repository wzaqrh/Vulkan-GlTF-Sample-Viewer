#include "SceneManager.h"
#include "AnimatedModel.h"
#include "ResourceUuid.h"
#include <algorithm>
#include <cassert>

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
	for (const HMaterial& materialHandle : model.materials_) {
		const Material* material = materialHandle.get();
		if (!material) continue;
		material->uploadDescriptorSet2Gpu(model.textures_, writeParams);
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

	ModelRecord record{};
	record.id = createResourceUuid();
	record.model = std::make_shared<AnimatedModel>(vulkanDevice_, descriptorPool_, queue_);
	record.model->id_ = record.id;
	record.model->rootTransform_ = glm::mat4(1.0f);
	record.debugName = debugName;

	modelRecords_.push_back(record);
	modelHandles_.emplace_back(this, record.id);
	return modelHandles_.back();
}

void SceneManager::retireModel(const HAnimatedModel& modelHandle, uint32_t currentFrameIndex)
{
	if (!modelHandle) return;
	ModelRecord* record = findModelRecord(modelHandle.id());
	if (!record || !record->model) return;

	removeModel(*record->model);
	const uint32_t retireFrameIndex = (currentFrameIndex + gltfviewer::kMaxFramesInFlight - 1u) % gltfviewer::kMaxFramesInFlight;
	deferredDestroyedModelsByFrame_[retireFrameIndex].push_back(record->model);
	eraseModelRecord(modelHandle.id());
}

void SceneManager::collectRetiredModels(uint32_t frameIndex)
{
	if (frameIndex >= deferredDestroyedModelsByFrame_.size()) return;
	auto& bucket = deferredDestroyedModelsByFrame_[frameIndex];
	for (auto& model : bucket) {
		if (!model) continue;
		model->destroy();
		model.reset();
	}
	bucket.clear();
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
	for (auto& record : modelRecords_) {
		if (!record.model) continue;
		removeModel(*record.model);
		record.model->destroy();
		record.model.reset();
	}
	modelRecords_.clear();
	modelHandles_.clear();
}

const std::vector<HAnimatedModel>& SceneManager::modelHandles() const
{
	return modelHandles_;
}

const std::string* SceneManager::tryGetModelDebugName(const HAnimatedModel& modelHandle) const
{
	const ModelRecord* record = findModelRecord(modelHandle.id());
	if (!record) return nullptr;
	return &record->debugName;
}

bool SceneManager::registerModelResources(
	AnimatedModel& model,
	std::vector<Material>&& materials,
	std::vector<vks::Texture2D>&& textures,
	Geometry&& geometry,
	uint32_t localDefaultMaterialIndex)
{
	removeModel(model);

	ModelResourceBinding binding{};
	binding.model = &model;
	binding.textureOffset = textureArray_.size();
	binding.textureCount = static_cast<uint32_t>(textures.size());
	binding.materialOffset = materialArray_.size();
	binding.materialCount = static_cast<uint32_t>(materials.size());
	binding.geometryIndex = meshArray_.append(std::move(geometry));
	const uint32_t safeLocalDefaultIndex = binding.materialCount > 0
		? std::min(localDefaultMaterialIndex, binding.materialCount - 1u)
		: 0u;
	binding.defaultMaterialIndex = binding.materialOffset + safeLocalDefaultIndex;

	textureArray_.append(std::move(textures));
	materialArray_.append(std::move(materials));
	bindings_.push_back(binding);
	applyBindingToModel(bindings_.back());
	return true;
}

void SceneManager::removeModel(AnimatedModel& model)
{
	const auto it = std::find_if(bindings_.begin(), bindings_.end(), [&](const ModelResourceBinding& binding) {
		return binding.model == &model;
	});
	if (it == bindings_.end()) {
		clearModelBinding(model);
		return;
	}

	const ModelResourceBinding removed = *it;
	meshArray_.erase(removed.geometryIndex);
	materialArray_.erase(removed.materialOffset, removed.materialCount);
	textureArray_.erase(removed.textureOffset, removed.textureCount);
	clearModelBinding(model);
	bindings_.erase(it);

	for (auto& binding : bindings_) {
		if (binding.textureOffset > removed.textureOffset) binding.textureOffset -= removed.textureCount;
		if (binding.materialOffset > removed.materialOffset) binding.materialOffset -= removed.materialCount;
		if (binding.geometryIndex > removed.geometryIndex) binding.geometryIndex -= 1;

		if (binding.defaultMaterialIndex >= removed.materialOffset + removed.materialCount) {
			binding.defaultMaterialIndex -= removed.materialCount;
		}
		else if (binding.defaultMaterialIndex >= removed.materialOffset) {
			binding.defaultMaterialIndex = binding.materialOffset;
		}
		applyBindingToModel(binding);
	}
}

void SceneManager::clear()
{
	clearModels();
	for (auto& binding : bindings_) {
		if (binding.model) clearModelBinding(*binding.model);
	}
	bindings_.clear();
	meshArray_.clear();
	materialArray_.clear();
	textureArray_.clear();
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

const ModelResourceBinding* SceneManager::findBinding(const AnimatedModel& model) const
{
	const auto it = std::find_if(bindings_.begin(), bindings_.end(), [&](const ModelResourceBinding& binding) {
		return binding.model == &model;
	});
	return (it == bindings_.end()) ? nullptr : &(*it);
}

const std::vector<ModelResourceBinding>& SceneManager::bindings() const
{
	return bindings_;
}

void SceneManager::applyBindingToModel(const ModelResourceBinding& binding) const
{
	if (!binding.model) return;

	binding.model->geometry_.reset();
	const Geometry* geometry = meshArray_.tryGet(binding.geometryIndex);
	if (geometry) {
		binding.model->geometry_.assign(const_cast<SceneManager*>(this), geometry->id);
	}

	binding.model->textures_.clear();
	binding.model->textures_.reserve(binding.textureCount);
	for (uint32_t i = 0; i < binding.textureCount; ++i) {
		const vks::Texture2D* texture = textureArray_.tryGet(binding.textureOffset + i);
		if (!texture) continue;
		binding.model->textures_.emplace_back(const_cast<SceneManager*>(this), texture->id);
	}

	binding.model->materials_.clear();
	binding.model->materials_.reserve(binding.materialCount);
	for (uint32_t i = 0; i < binding.materialCount; ++i) {
		const Material* material = materialArray_.tryGet(binding.materialOffset + i);
		if (!material) continue;
		binding.model->materials_.emplace_back(const_cast<SceneManager*>(this), material->properties.id);
	}

	binding.model->defaultMaterial_.reset();
	const Material* defaultMaterial = materialArray_.tryGet(binding.defaultMaterialIndex);
	if (defaultMaterial) {
		binding.model->defaultMaterial_.assign(const_cast<SceneManager*>(this), defaultMaterial->properties.id);
	}
}

void SceneManager::clearModelBinding(AnimatedModel& model) const
{
	model.geometry_.reset();
	model.textures_.clear();
	model.materials_.clear();
	model.defaultMaterial_.reset();
}

SceneManager::ModelRecord* SceneManager::findModelRecord(const gltfviewer::Uuid& id)
{
	const auto it = std::find_if(modelRecords_.begin(), modelRecords_.end(), [&](const ModelRecord& record) {
		return record.id == id;
	});
	return (it == modelRecords_.end()) ? nullptr : &(*it);
}

const SceneManager::ModelRecord* SceneManager::findModelRecord(const gltfviewer::Uuid& id) const
{
	const auto it = std::find_if(modelRecords_.begin(), modelRecords_.end(), [&](const ModelRecord& record) {
		return record.id == id;
	});
	return (it == modelRecords_.end()) ? nullptr : &(*it);
}

SceneManager::ModelRecord* SceneManager::findModelRecord(AnimatedModel* model)
{
	const auto it = std::find_if(modelRecords_.begin(), modelRecords_.end(), [&](const ModelRecord& record) {
		return record.model.get() == model;
	});
	return (it == modelRecords_.end()) ? nullptr : &(*it);
}

const SceneManager::ModelRecord* SceneManager::findModelRecord(const AnimatedModel* model) const
{
	const auto it = std::find_if(modelRecords_.begin(), modelRecords_.end(), [&](const ModelRecord& record) {
		return record.model.get() == model;
	});
	return (it == modelRecords_.end()) ? nullptr : &(*it);
}

void SceneManager::eraseModelRecord(const gltfviewer::Uuid& id)
{
	modelRecords_.erase(std::remove_if(modelRecords_.begin(), modelRecords_.end(), [&](const ModelRecord& record) {
		return record.id == id;
	}), modelRecords_.end());
	modelHandles_.erase(std::remove_if(modelHandles_.begin(), modelHandles_.end(), [&](const HAnimatedModel& handle) {
		return handle.id() == id;
	}), modelHandles_.end());
}

AnimatedModel* SceneManager::findModel(const gltfviewer::Uuid& id)
{
	ModelRecord* record = findModelRecord(id);
	return record ? record->model.get() : nullptr;
}

const AnimatedModel* SceneManager::findModel(const gltfviewer::Uuid& id) const
{
	const ModelRecord* record = findModelRecord(id);
	return record ? record->model.get() : nullptr;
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
