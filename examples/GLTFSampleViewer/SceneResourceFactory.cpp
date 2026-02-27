#include "SceneResourceFactory.h"
#include "AnimatedModel.h"
#include "SceneResourceManager.h"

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

void remapNodeMaterialIndex(AnimatedModelNode* node, uint32_t materialOffset, uint32_t materialCount, uint32_t defaultMaterialIndex)
{
	if (!node) return;
	for (auto& primitive : node->mesh.primitives) {
		if (primitive.materialIndex < 0 || primitive.materialIndex >= static_cast<int32_t>(materialCount)) {
			primitive.materialIndex = static_cast<int32_t>(defaultMaterialIndex);
		}
		else {
			primitive.materialIndex = static_cast<int32_t>(materialOffset + primitive.materialIndex);
		}
	}
	for (auto* child : node->children) {
		remapNodeMaterialIndex(child, materialOffset, materialCount, defaultMaterialIndex);
	}
}

void remapModelMaterialIndex(AnimatedModel& model)
{
	for (auto* node : model.nodes_) {
		remapNodeMaterialIndex(node, model.materialOffset_, model.materialCount_, model.defaultMaterialIndex_);
	}
}
}

void SceneResourceFactory::setContext(
	vks::VulkanDevice* vulkanDevice,
	VkQueue queue,
	MaterialFactory* materialFactory,
	SceneResourceManager* resourceManager)
{
	vulkanDevice_ = vulkanDevice;
	queue_ = queue;
	materialFactory_ = materialFactory;
	resourceManager_ = resourceManager;
}

void SceneResourceFactory::resetModelResources(AnimatedModel& model) const
{
	if (resourceManager_) resourceManager_->removeModel(model);
	model.reset();
}

bool SceneResourceFactory::loadModel(AnimatedModel& model, tinygltf::Model& gltfInput, bool flipY) const
{
	if (!vulkanDevice_ || !materialFactory_ || !resourceManager_) return false;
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
	if (!textureFactory_.createFromGltf(vulkanDevice_, queue_, gltfInput, textures)) {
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
		model.loadNode(node, scene.nodes[i], gltfInput, nullptr, indexBuffer, vertexBuffer, flipY);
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
	geometry.rebuild(model.nodes_);

	if (!resourceManager_->registerModelResources(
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

	remapModelMaterialIndex(model);
	return true;
}
