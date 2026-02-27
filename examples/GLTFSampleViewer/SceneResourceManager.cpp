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

void MaterialArray::uploadDescriptorSet2GpuForModel(
	const AnimatedModel& model,
	const TextureArray& textures,
	std::vector<VkWriteDescriptorSet>& writeParams) const
{
	if (model.materialCount_ == 0) return;
	const uint32_t end = std::min(model.materialOffset_ + model.materialCount_, static_cast<uint32_t>(materials_.size()));
	for (uint32_t i = model.materialOffset_; i < end; ++i) {
		materials_[i].uploadDescriptorSet2Gpu(textures.textures(), writeParams, static_cast<int>(model.textureOffset_));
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
	binding.model->geometryIndex_ = static_cast<int>(binding.geometryIndex);
	binding.model->textureOffset_ = binding.textureOffset;
	binding.model->textureCount_ = binding.textureCount;
	binding.model->materialOffset_ = binding.materialOffset;
	binding.model->materialCount_ = binding.materialCount;
	binding.model->defaultMaterialIndex_ = binding.defaultMaterialIndex;
}

void SceneResourceManager::clearModelBinding(AnimatedModel& model) const
{
	model.geometryIndex_ = -1;
	model.textureOffset_ = 0;
	model.textureCount_ = 0;
	model.materialOffset_ = 0;
	model.materialCount_ = 0;
	model.defaultMaterialIndex_ = 0;
}
