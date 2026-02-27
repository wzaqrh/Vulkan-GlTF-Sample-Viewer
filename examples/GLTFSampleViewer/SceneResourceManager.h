#pragma once
#include "Material.h"
#include "Mesh.h"
#include <cstdint>
#include <vector>

class AnimatedModel;

struct ModelResourceBinding
{
	AnimatedModel* model = nullptr;
	uint32_t textureOffset = 0;
	uint32_t textureCount = 0;
	uint32_t materialOffset = 0;
	uint32_t materialCount = 0;
	uint32_t geometryIndex = 0;
	uint32_t defaultMaterialIndex = 0;
};

class TextureArray
{
public:
	uint32_t append(std::vector<vks::Texture2D>&& textures);
	void erase(uint32_t offset, uint32_t count);
	void clear();

	vks::Texture2D* tryGet(uint32_t index);
	const vks::Texture2D* tryGet(uint32_t index) const;
	std::vector<vks::Texture2D>& textures();
	const std::vector<vks::Texture2D>& textures() const;
	uint32_t size() const;

private:
	std::vector<vks::Texture2D> textures_;
};

class MaterialArray
{
public:
	uint32_t append(std::vector<Material>&& materials);
	void erase(uint32_t offset, uint32_t count);
	void clear();

	const Material* tryGet(uint32_t index) const;
	const Material& at(uint32_t index) const;
	std::vector<Material>& materials();
	const std::vector<Material>& materials() const;
	uint32_t size() const;

	void uploadDescriptorSet2GpuForModel(const AnimatedModel& model, std::vector<VkWriteDescriptorSet>& writeParams) const;

private:
	std::vector<Material> materials_;
};

class MeshArray
{
public:
	void setDevice(VkDevice device);

	uint32_t append(Geometry&& geometry);
	void erase(uint32_t index);
	void clear();

	Geometry* tryGet(uint32_t index);
	const Geometry* tryGet(uint32_t index) const;
	std::vector<Geometry>& geometries();
	const std::vector<Geometry>& geometries() const;
	uint32_t size() const;

private:
	VkDevice device_ = VK_NULL_HANDLE;
	std::vector<Geometry> geometries_;
};

class SceneResourceManager
{
public:
	void setDevice(VkDevice device);

	bool registerModelResources(
		AnimatedModel& model,
		std::vector<Material>&& materials,
		std::vector<vks::Texture2D>&& textures,
		Geometry&& geometry,
		uint32_t localDefaultMaterialIndex);

	void removeModel(AnimatedModel& model);
	void clear();

	TextureArray& textureArray();
	MaterialArray& materialArray();
	MeshArray& meshArray();

	const TextureArray& textureArray() const;
	const MaterialArray& materialArray() const;
	const MeshArray& meshArray() const;

	vks::Texture2D* findTexture(const gltfviewer::Uuid& id);
	const vks::Texture2D* findTexture(const gltfviewer::Uuid& id) const;
	Material* findMaterial(const gltfviewer::Uuid& id);
	const Material* findMaterial(const gltfviewer::Uuid& id) const;
	Geometry* findGeometry(const gltfviewer::Uuid& id);
	const Geometry* findGeometry(const gltfviewer::Uuid& id) const;

	const ModelResourceBinding* findBinding(const AnimatedModel& model) const;
	const std::vector<ModelResourceBinding>& bindings() const;

private:
	void applyBindingToModel(const ModelResourceBinding& binding) const;
	void clearModelBinding(AnimatedModel& model) const;

	std::vector<ModelResourceBinding> bindings_{};
	TextureArray textureArray_{};
	MaterialArray materialArray_{};
	MeshArray meshArray_{};
};
