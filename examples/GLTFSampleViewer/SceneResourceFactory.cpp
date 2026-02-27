#include "SceneResourceFactory.h"
#include "AnimatedModel.h"
#include "Material.h"

void SceneResourceFactory::setContext(vks::VulkanDevice* vulkanDevice, VkQueue queue, MaterialFactory* materialFactory)
{
	vulkanDevice_ = vulkanDevice;
	queue_ = queue;
	materialFactory_ = materialFactory;
}

void SceneResourceFactory::resetModelResources(AnimatedModel& model) const
{
	model.reset();
}

bool SceneResourceFactory::loadModel(AnimatedModel& model, tinygltf::Model& gltfInput, bool flipY) const
{
	if (!vulkanDevice_ || !materialFactory_) return false;
	resetModelResources(model);

	model.loadMaterials(gltfInput, *materialFactory_);
	if (!textureFactory_.createFromGltf(vulkanDevice_, queue_, gltfInput, model.images_)) return false;

	std::vector<uint32_t> indexBuffer;
	std::vector<Vertex> vertexBuffer;
	if (gltfInput.scenes.empty()) return false;
	const tinygltf::Scene& scene = gltfInput.scenes[0];
	for (size_t i = 0; i < scene.nodes.size(); ++i) {
		const tinygltf::Node& node = gltfInput.nodes[scene.nodes[i]];
		model.loadNode(node, scene.nodes[i], gltfInput, nullptr, indexBuffer, vertexBuffer, flipY);
	}

	model.loadAnimations(gltfInput);
	model.loadSkins(gltfInput);
	return meshFactory_.createFromCpuBuffers(
		vulkanDevice_,
		queue_,
		vertexBuffer.data(),
		vertexBuffer.size(),
		sizeof(Vertex),
		indexBuffer,
		model.vertices,
		model.indices);
}
