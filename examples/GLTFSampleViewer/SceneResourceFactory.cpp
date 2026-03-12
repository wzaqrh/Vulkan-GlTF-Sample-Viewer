#include "SceneResourceFactory.h"
#include "AnimatedModel.h"
#include "SceneManager.h"
#include "VulkanCommand.h"
#include "VulkanCommandTaskManager.h"

namespace
{
void destroyMaterials(std::vector<Material>& materials)
{
	for (auto& material : materials) {
		material.dispose();
	}
	materials.clear();
}

void destroyTextures(std::vector<vks::Texture2D>& textures)
{
	for (auto& texture : textures) {
		texture.destroy();
	}
	textures.clear();
}

}

void SceneResourceFactory::setContext(
	vks::VulkanDevice* vulkanDevice,
	VkQueue queue,
	MaterialFactory* materialFactory,
	SceneManager* sceneManager,
	vks::CommandTaskManager* commandTaskManager)
{
	vulkanDevice_ = vulkanDevice;
	queue_ = queue;
	materialFactory_ = materialFactory;
	sceneManager_ = sceneManager;
	commandTaskManager_ = commandTaskManager;
}

void SceneResourceFactory::resetModelResources(AnimatedModel& model) const
{
	if (sceneManager_) sceneManager_->removeModel(model);
	model.reset();
}

bool SceneResourceFactory::loadModel(AnimatedModel& model, tinygltf::Model& gltfInput, bool flipY) const
{
	if (!vulkanDevice_ || !materialFactory_ || !sceneManager_) return false;
	resetModelResources(model);
	auto resetOnError = [&]() {
		resetModelResources(model);
		return false;
	};

	std::vector<Material> materials;
	materials.reserve(gltfInput.materials.size() + 1);
	for (auto& gltfMaterial : gltfInput.materials) {
		materials.push_back(materialFactory_->createMaterial(gltfMaterial));
	}
	if (materials.empty()) {
		materials.push_back(materialFactory_->createDefaultMaterial());
	}
	const uint32_t localDefaultMaterialIndex = 0;

	std::vector<vks::Texture2D> textures;
	vks::VulkanCommandRAII textureUploadBatch(commandTaskManager_ ? commandTaskManager_->allocPrimaryCmd(queue_) : vks::VulkanCommand{});
	auto* uploadCommand = textureUploadBatch.command();
	if (!textureFactory_.createFromGltf(vulkanDevice_, queue_, gltfInput, textures, uploadCommand)) {
		destroyMaterials(materials);
		return resetOnError();
	}

	std::vector<uint32_t> indexBuffer;
	std::vector<Vertex> vertexBuffer;
	if (gltfInput.scenes.empty()) {
		destroyMaterials(materials);
		destroyTextures(textures);
		return resetOnError();
	}
	const tinygltf::Scene& scene = gltfInput.scenes[0];
	for (size_t i = 0; i < scene.nodes.size(); ++i) {
		const tinygltf::Node& node = gltfInput.nodes[scene.nodes[i]];
		model.loadNode(node, scene.nodes[i], gltfInput, AnimatedModelNode::kInvalidIndex, indexBuffer, vertexBuffer, flipY);
	}

	model.loadAnimations(gltfInput);
	model.loadSkins(gltfInput);

	Geometry geometry;
	if (!meshFactory_.createFromCpuBuffers(
		vulkanDevice_,
		queue_,
		vertexBuffer.data(),
		vertexBuffer.size(),
		sizeof(Vertex),
		indexBuffer,
		geometry.vertexBuffer,
		geometry.indexBuffer)) {
		destroyMaterials(materials);
		destroyTextures(textures);
		geometry.destroy(vulkanDevice_->logicalDevice);
		return resetOnError();
	}
	geometry.rebuild(model.nodes_, std::move(vertexBuffer), std::move(indexBuffer));

	if (!sceneManager_->registerModelResources(
		model,
		std::move(materials),
		std::move(textures),
		std::move(geometry),
		localDefaultMaterialIndex)) {
		destroyMaterials(materials);
		destroyTextures(textures);
		geometry.destroy(vulkanDevice_->logicalDevice);
		return resetOnError();
	}
	return true;
}
