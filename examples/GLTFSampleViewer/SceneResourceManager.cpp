#include "SceneResourceManager.h"
#include "AnimatedModel.h"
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

void SceneResourceManager::setDevice(VkDevice device)
{
	meshArray_.setDevice(device);
}

bool SceneResourceManager::registerModelResources(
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

void SceneResourceManager::removeModel(AnimatedModel& model)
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

void SceneResourceManager::clear()
{
	for (auto& binding : bindings_) {
		if (binding.model) clearModelBinding(*binding.model);
	}
	bindings_.clear();
	meshArray_.clear();
	materialArray_.clear();
	textureArray_.clear();
}

TextureArray& SceneResourceManager::textureArray()
{
	return textureArray_;
}

MaterialArray& SceneResourceManager::materialArray()
{
	return materialArray_;
}

MeshArray& SceneResourceManager::meshArray()
{
	return meshArray_;
}

const TextureArray& SceneResourceManager::textureArray() const
{
	return textureArray_;
}

const MaterialArray& SceneResourceManager::materialArray() const
{
	return materialArray_;
}

const MeshArray& SceneResourceManager::meshArray() const
{
	return meshArray_;
}

const ModelResourceBinding* SceneResourceManager::findBinding(const AnimatedModel& model) const
{
	const auto it = std::find_if(bindings_.begin(), bindings_.end(), [&](const ModelResourceBinding& binding) {
		return binding.model == &model;
	});
	return (it == bindings_.end()) ? nullptr : &(*it);
}

const std::vector<ModelResourceBinding>& SceneResourceManager::bindings() const
{
	return bindings_;
}

void SceneResourceManager::applyBindingToModel(const ModelResourceBinding& binding) const
{
	if (!binding.model) return;

	binding.model->geometry_.reset();
	const Geometry* geometry = meshArray_.tryGet(binding.geometryIndex);
	if (geometry) {
		binding.model->geometry_.assign(const_cast<SceneResourceManager*>(this), geometry->id);
	}

	binding.model->textures_.clear();
	binding.model->textures_.reserve(binding.textureCount);
	for (uint32_t i = 0; i < binding.textureCount; ++i) {
		const vks::Texture2D* texture = textureArray_.tryGet(binding.textureOffset + i);
		if (!texture) continue;
		binding.model->textures_.emplace_back(const_cast<SceneResourceManager*>(this), texture->id);
	}

	binding.model->materials_.clear();
	binding.model->materials_.reserve(binding.materialCount);
	for (uint32_t i = 0; i < binding.materialCount; ++i) {
		const Material* material = materialArray_.tryGet(binding.materialOffset + i);
		if (!material) continue;
		binding.model->materials_.emplace_back(const_cast<SceneResourceManager*>(this), material->properties.id);
	}

	binding.model->defaultMaterial_.reset();
	const Material* defaultMaterial = materialArray_.tryGet(binding.defaultMaterialIndex);
	if (defaultMaterial) {
		binding.model->defaultMaterial_.assign(const_cast<SceneResourceManager*>(this), defaultMaterial->properties.id);
	}
}

void SceneResourceManager::clearModelBinding(AnimatedModel& model) const
{
	model.geometry_.reset();
	model.textures_.clear();
	model.materials_.clear();
	model.defaultMaterial_.reset();
}

vks::Texture2D* SceneResourceManager::findTexture(const gltfviewer::Uuid& id)
{
	for (auto& texture : textureArray_.textures()) {
		if (texture.id == id) return &texture;
	}
	return nullptr;
}

const vks::Texture2D* SceneResourceManager::findTexture(const gltfviewer::Uuid& id) const
{
	for (const auto& texture : textureArray_.textures()) {
		if (texture.id == id) return &texture;
	}
	return nullptr;
}

Material* SceneResourceManager::findMaterial(const gltfviewer::Uuid& id)
{
	for (auto& material : materialArray_.materials()) {
		if (material.properties.id == id) return &material;
	}
	return nullptr;
}

const Material* SceneResourceManager::findMaterial(const gltfviewer::Uuid& id) const
{
	for (const auto& material : materialArray_.materials()) {
		if (material.properties.id == id) return &material;
	}
	return nullptr;
}

Geometry* SceneResourceManager::findGeometry(const gltfviewer::Uuid& id)
{
	for (auto& geometry : meshArray_.geometries()) {
		if (geometry.id == id) return &geometry;
	}
	return nullptr;
}

const Geometry* SceneResourceManager::findGeometry(const gltfviewer::Uuid& id) const
{
	for (const auto& geometry : meshArray_.geometries()) {
		if (geometry.id == id) return &geometry;
	}
	return nullptr;
}
