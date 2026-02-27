#include "SceneResourceManager.h"
#include <algorithm>

namespace
{
void collectModelMeshes(AnimatedModelNode* node, std::vector<Mesh*>& meshes)
{
	if (!node) return;
	meshes.push_back(&node->mesh);
	for (auto* child : node->children) {
		collectModelMeshes(child, meshes);
	}
}
}

void TextureArray::addModel(AnimatedModel& model)
{
	for (auto& texture : model.images_) {
		textures_.push_back(&texture);
	}
}

void TextureArray::removeModel(AnimatedModel& model)
{
	textures_.erase(
		std::remove_if(textures_.begin(), textures_.end(), [&](vks::Texture2D* texture) {
			for (auto& modelTexture : model.images_) {
				if (texture == &modelTexture) return true;
			}
			return false;
		}),
		textures_.end());
}

void TextureArray::clear()
{
	textures_.clear();
}

const std::vector<vks::Texture2D*>& TextureArray::textures() const
{
	return textures_;
}

void MaterialArray::addModel(AnimatedModel& model)
{
	for (auto& material : model.materials_) {
		materials_.push_back(&material.properties);
	}
}

void MaterialArray::removeModel(AnimatedModel& model)
{
	materials_.erase(
		std::remove_if(materials_.begin(), materials_.end(), [&](MaterialProperties* props) {
			for (auto& material : model.materials_) {
				if (props == &material.properties) return true;
			}
			return false;
		}),
		materials_.end());
}

void MaterialArray::clear()
{
	materials_.clear();
}

const std::vector<MaterialProperties*>& MaterialArray::materials() const
{
	return materials_;
}

void MeshArray::addModel(AnimatedModel& model)
{
	for (auto* root : model.nodes_) {
		collectModelMeshes(root, meshes_);
	}
}

void MeshArray::removeModel(AnimatedModel& model)
{
	std::vector<Mesh*> modelMeshes;
	for (auto* root : model.nodes_) {
		collectModelMeshes(root, modelMeshes);
	}

	meshes_.erase(
		std::remove_if(meshes_.begin(), meshes_.end(), [&](Mesh* mesh) {
			return std::find(modelMeshes.begin(), modelMeshes.end(), mesh) != modelMeshes.end();
		}),
		meshes_.end());
}

void MeshArray::clear()
{
	meshes_.clear();
}

const std::vector<Mesh*>& MeshArray::meshes() const
{
	return meshes_;
}

void SceneResourceManager::addModel(AnimatedModel& model)
{
	textureArray_.addModel(model);
	materialArray_.addModel(model);
	meshArray_.addModel(model);
}

void SceneResourceManager::removeModel(AnimatedModel& model)
{
	textureArray_.removeModel(model);
	materialArray_.removeModel(model);
	meshArray_.removeModel(model);
}

void SceneResourceManager::clear()
{
	textureArray_.clear();
	materialArray_.clear();
	meshArray_.clear();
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
