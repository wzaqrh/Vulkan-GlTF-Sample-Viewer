#pragma once
#include "Material.h"
#include "Mesh.h"
#include "SceneResourceHandle.h"
#include "GpuDrivenStructs.h"
#include "GLTFConfig.h"
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class AnimatedModel;

class TextureArray
{
public:
	uint32_t append(std::vector<vks::Texture2D>&& textures);
	bool eraseById(const gltfviewer::Uuid& id);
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
	bool eraseById(const gltfviewer::Uuid& id);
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
	bool eraseById(const gltfviewer::Uuid& id);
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

class SceneManager
{
public:
	struct RetiredModelRecord
	{
		std::shared_ptr<AnimatedModel> model;
		gltfviewer::Uuid geometryId{};
		std::vector<gltfviewer::Uuid> materialIds;
		std::vector<gltfviewer::Uuid> textureIds;
	};

	void setDevice(VkDevice device);
	void setModelCreateContext(vks::VulkanDevice* vulkanDevice, VkDescriptorPool descriptorPool, VkQueue queue);

	HAnimatedModel createModel(const std::string& debugName = std::string());
	void retireModel(const HAnimatedModel& modelHandle, uint32_t currentFrameIndex);
	void collectRetiredModels(uint32_t frameIndex);
	void collectAllRetiredModels();
	void clearModels();

	const std::string* tryGetModelDebugName(const HAnimatedModel& modelHandle) const;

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
	bool consumeGdrStaticDirty();
	void markGdrStaticDirty();
	void buildPrimitiveGpuArray(const std::vector<HAnimatedModel>& models, std::vector<PrimitiveGpu>& outPrimitives) const;
	void buildPrimitiveGpuArrayAll(const std::vector<HAnimatedModel>& models, std::vector<PrimitiveGpu>& outPrimitives) const;
	void buildInstanceGpuArrayOpaque(const std::vector<HAnimatedModel>& models, std::vector<InstanceGpu>& outInstances) const;
	void buildShadowInstanceGpuArrayOpaque(const std::vector<HAnimatedModel>& models, std::vector<InstanceGpu>& outInstances) const;
	void buildShadowInstanceGpuArrayCutout(const std::vector<HAnimatedModel>& models, std::vector<InstanceGpu>& outInstances) const;
	void buildInstanceGpuArrayAll(const std::vector<HAnimatedModel>& models, std::vector<InstanceGpu>& outInstances, uint32_t* outOpaqueCount, uint32_t* outCutoutCount, uint32_t* outTransmissionCount, uint32_t* outTransparentCount) const;

	const TextureArray& textureArray() const;
	const MaterialArray& materialArray() const;
	const MeshArray& meshArray() const;

	AnimatedModel* findModel(const gltfviewer::Uuid& id);
	const AnimatedModel* findModel(const gltfviewer::Uuid& id) const;
	vks::Texture2D* findTexture(const gltfviewer::Uuid& id);
	const vks::Texture2D* findTexture(const gltfviewer::Uuid& id) const;
	Material* findMaterial(const gltfviewer::Uuid& id);
	const Material* findMaterial(const gltfviewer::Uuid& id) const;
	Geometry* findGeometry(const gltfviewer::Uuid& id);
	const Geometry* findGeometry(const gltfviewer::Uuid& id) const;

private:
	void assignModelResources(
		AnimatedModel& model,
		uint32_t textureOffset,
		uint32_t textureCount,
		uint32_t materialOffset,
		uint32_t materialCount,
		uint32_t geometryIndex,
		uint32_t localDefaultMaterialIndex);
	void collectModelResourceIds(const AnimatedModel& model, RetiredModelRecord& record) const;
	void clearModelBinding(AnimatedModel& model) const;

	VkDevice device_ = VK_NULL_HANDLE;
	vks::VulkanDevice* vulkanDevice_ = nullptr;
	VkDescriptorPool descriptorPool_ = VK_NULL_HANDLE;
	VkQueue queue_ = VK_NULL_HANDLE;

	std::vector<std::shared_ptr<AnimatedModel>> models_{};
	std::array<std::vector<RetiredModelRecord>, gltfviewer::kMaxFramesInFlight> deferredDestroyedModelsByFrame_{};
	TextureArray textureArray_{};
	MaterialArray materialArray_{};
	MeshArray meshArray_{};
	bool gdrStaticDirty_ = false;
};
