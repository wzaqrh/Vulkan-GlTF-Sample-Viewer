#include "SceneResourceHandle.h"
#include "SceneManager.h"
#include <cassert>

template<typename T>
struct SceneResourceHandleTraits;

template<>
struct SceneResourceHandleTraits<AnimatedModel>
{
	static AnimatedModel* resolve(SceneManager* manager, const gltfviewer::Uuid& id) { return manager ? manager->findModel(id) : nullptr; }
	static const AnimatedModel* resolve(const SceneManager* manager, const gltfviewer::Uuid& id) { return manager ? manager->findModel(id) : nullptr; }
};

template<>
struct SceneResourceHandleTraits<Material>
{
	static Material* resolve(SceneManager* manager, const gltfviewer::Uuid& id) { return manager ? manager->findMaterial(id) : nullptr; }
	static const Material* resolve(const SceneManager* manager, const gltfviewer::Uuid& id) { return manager ? manager->findMaterial(id) : nullptr; }
};

template<>
struct SceneResourceHandleTraits<vks::Texture2D>
{
	static vks::Texture2D* resolve(SceneManager* manager, const gltfviewer::Uuid& id) { return manager ? manager->findTexture(id) : nullptr; }
	static const vks::Texture2D* resolve(const SceneManager* manager, const gltfviewer::Uuid& id) { return manager ? manager->findTexture(id) : nullptr; }
};

template<>
struct SceneResourceHandleTraits<Geometry>
{
	static Geometry* resolve(SceneManager* manager, const gltfviewer::Uuid& id) { return manager ? manager->findGeometry(id) : nullptr; }
	static const Geometry* resolve(const SceneManager* manager, const gltfviewer::Uuid& id) { return manager ? manager->findGeometry(id) : nullptr; }
};

template<typename T>
SceneResourceHandle<T>::SceneResourceHandle()
{
}

template<typename T>
SceneResourceHandle<T>::SceneResourceHandle(SceneManager* manager, const gltfviewer::Uuid& id)
	: manager_(manager), id_(id)
{
}

template<typename T>
void SceneResourceHandle<T>::assign(SceneManager* manager, const gltfviewer::Uuid& id)
{
	manager_ = manager;
	id_ = id;
}

template<typename T>
void SceneResourceHandle<T>::reset()
{
	manager_ = nullptr;
	id_.clear();
}

template<typename T>
bool SceneResourceHandle<T>::isValid() const
{
	return manager_ != nullptr && !id_.is_nil();
}

template<typename T>
SceneResourceHandle<T>::operator bool() const
{
	return isValid() && get() != nullptr;
}

template<typename T>
T* SceneResourceHandle<T>::get()
{
	return isValid() ? SceneResourceHandleTraits<T>::resolve(manager_, id_) : nullptr;
}

template<typename T>
const T* SceneResourceHandle<T>::get() const
{
	return isValid() ? SceneResourceHandleTraits<T>::resolve(manager_, id_) : nullptr;
}

template<typename T>
T& SceneResourceHandle<T>::operator*()
{
	T* ptr = get();
	assert(ptr);
	return *ptr;
}

template<typename T>
const T& SceneResourceHandle<T>::operator*() const
{
	const T* ptr = get();
	assert(ptr);
	return *ptr;
}

template<typename T>
T* SceneResourceHandle<T>::operator->()
{
	T* ptr = get();
	assert(ptr);
	return ptr;
}

template<typename T>
const T* SceneResourceHandle<T>::operator->() const
{
	const T* ptr = get();
	assert(ptr);
	return ptr;
}

template<typename T>
const gltfviewer::Uuid& SceneResourceHandle<T>::id() const
{
	return id_;
}

template<typename T>
SceneManager* SceneResourceHandle<T>::manager() const
{
	return manager_;
}

template class SceneResourceHandle<AnimatedModel>;
template class SceneResourceHandle<Material>;
template class SceneResourceHandle<vks::Texture2D>;
template class SceneResourceHandle<Geometry>;
