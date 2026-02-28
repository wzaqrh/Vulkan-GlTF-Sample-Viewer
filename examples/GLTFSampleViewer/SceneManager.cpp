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
	AnimatedModel* model = findModel(modelHandle.id());
	if (!model) return;

	removeModel(*model);
	const uint32_t retireFrameIndex = (currentFrameIndex + gltfviewer::kMaxFramesInFlight - 1u) % gltfviewer::kMaxFramesInFlight;
	const auto it = std::find_if(models_.begin(), models_.end(), [&](const std::shared_ptr<AnimatedModel>& rec) {
		return rec && rec->id_ == modelHandle.id();
	});
	if (it != models_.end()) {
		deferredDestroyedModelsByFrame_[retireFrameIndex].push_back(*it);
		models_.erase(it);
	}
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
