#pragma once
#include "AnimatedModel.h"
#include <vector>

class TextureArray
{
public:
	void addModel(AnimatedModel& model);
	void removeModel(AnimatedModel& model);
	void clear();

	const std::vector<vks::Texture2D*>& textures() const;

private:
	std::vector<vks::Texture2D*> textures_;
};

class MaterialArray
{
public:
	void addModel(AnimatedModel& model);
	void removeModel(AnimatedModel& model);
	void clear();

	const std::vector<MaterialProperties*>& materials() const;

private:
	std::vector<MaterialProperties*> materials_;
};

class MeshArray
{
public:
	void addModel(AnimatedModel& model);
	void removeModel(AnimatedModel& model);
	void clear();

	const std::vector<Mesh*>& meshes() const;

private:
	std::vector<Mesh*> meshes_;
};

class SceneResourceManager
{
public:
	void addModel(AnimatedModel& model);
	void removeModel(AnimatedModel& model);
	void clear();

	const TextureArray& textureArray() const;
	const MaterialArray& materialArray() const;
	const MeshArray& meshArray() const;

private:
	TextureArray textureArray_{};
	MaterialArray materialArray_{};
	MeshArray meshArray_{};
};
