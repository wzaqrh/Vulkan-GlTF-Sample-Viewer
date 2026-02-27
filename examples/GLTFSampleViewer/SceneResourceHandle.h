#pragma once
#include "uuid.h"

class SceneResourceManager;
class Material;
class Geometry;
namespace vks { class Texture2D; }

template<typename T>
class SceneResourceHandle
{
public:
	SceneResourceHandle();
	SceneResourceHandle(SceneResourceManager* manager, const gltfviewer::Uuid& id);

	void assign(SceneResourceManager* manager, const gltfviewer::Uuid& id);
	void reset();

	bool isValid() const;
	operator bool() const;

	T* get();
	const T* get() const;
	T* operator->();
	const T* operator->() const;

	const gltfviewer::Uuid& id() const;
	SceneResourceManager* manager() const;

private:
	SceneResourceManager* manager_ = nullptr;
	gltfviewer::Uuid id_{};
};

using HMaterial = SceneResourceHandle<Material>;
using HTexture = SceneResourceHandle<vks::Texture2D>;
using HGeometry = SceneResourceHandle<Geometry>;

extern template class SceneResourceHandle<Material>;
extern template class SceneResourceHandle<vks::Texture2D>;
extern template class SceneResourceHandle<Geometry>;
