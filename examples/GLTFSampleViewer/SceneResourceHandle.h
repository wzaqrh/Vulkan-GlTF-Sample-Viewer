#pragma once
#include "uuid.h"

class SceneManager;
class AnimatedModel;
class Material;
class Geometry;
namespace vks { class Texture2D; }

template<typename T>
class SceneResourceHandle
{
public:
	SceneResourceHandle();
	SceneResourceHandle(SceneManager* manager, const gltfviewer::Uuid& id);

	void assign(SceneManager* manager, const gltfviewer::Uuid& id);
	void reset();

	bool isValid() const;
	operator bool() const;

	T* get();
	const T* get() const;
	T& operator*();
	const T& operator*() const;
	T* operator->();
	const T* operator->() const;

	const gltfviewer::Uuid& id() const;
	SceneManager* manager() const;

private:
	SceneManager* manager_ = nullptr;
	gltfviewer::Uuid id_{};
};

using HAnimatedModel = SceneResourceHandle<AnimatedModel>;
using HMaterial = SceneResourceHandle<Material>;
using HTexture = SceneResourceHandle<vks::Texture2D>;
using HGeometry = SceneResourceHandle<Geometry>;

extern template class SceneResourceHandle<AnimatedModel>;
extern template class SceneResourceHandle<Material>;
extern template class SceneResourceHandle<vks::Texture2D>;
extern template class SceneResourceHandle<Geometry>;
