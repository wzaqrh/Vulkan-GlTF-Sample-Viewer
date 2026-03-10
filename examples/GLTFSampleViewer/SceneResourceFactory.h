#pragma once
#include "MeshFactory.h"
#include "TextureFactory.h"

class AnimatedModel;
class MaterialFactory;
class SceneManager;
namespace vks
{
class CommandTaskManager;
}

class SceneResourceFactory
{
public:
	void setContext(
		vks::VulkanDevice* vulkanDevice,
		VkQueue queue,
		MaterialFactory* materialFactory,
		SceneManager* sceneManager,
		vks::CommandTaskManager* commandTaskManager);
	bool loadModel(AnimatedModel& model, tinygltf::Model& gltfInput, bool flipY = false) const;
	void resetModelResources(AnimatedModel& model) const;

private:
	vks::VulkanDevice* vulkanDevice_ = nullptr;
	VkQueue queue_ = VK_NULL_HANDLE;
	MaterialFactory* materialFactory_ = nullptr;
	SceneManager* sceneManager_ = nullptr;
	vks::CommandTaskManager* commandTaskManager_ = nullptr;
	TextureFactory textureFactory_{};
	MeshFactory meshFactory_{};
};
