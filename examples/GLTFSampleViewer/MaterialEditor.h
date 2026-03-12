#pragma once
#include "SceneResourceHandle.h"
#include "uuid.h"
#include <glm/glm.hpp>
#include <cstdint>
#include <string>
#include <vector>

class Camera1;
class SceneManager;
class Material;
struct MaterialProperties;

struct MaterialPickSelection
{
	bool hasSelection = false;
	bool usedTrianglePrecision = false;
	bool usedSkinFallback = false;
	float hitDistance = 0.0f;
	gltfviewer::Uuid modelId{};
	gltfviewer::Uuid materialId{};
	int nodeIndex = -1;
	int primitiveIndex = -1;
	int primitiveMaterialIndex = -1;
	std::string modelName;
	std::string materialName;
	std::string status;
};

class MaterialEditor
{
public:
	void clearSelection();
	void setStatusMessage(const std::string& status);
	void invalidateIfModelMissing(const std::vector<HAnimatedModel>& sceneModels);
	void invalidateIfMaterialMissing(const SceneManager& sceneManager);
	bool pickFromScreen(
		float mouseX,
		float mouseY,
		uint32_t viewportWidth,
		uint32_t viewportHeight,
		const Camera1& camera,
		const std::vector<HAnimatedModel>& sceneModels);
	bool applySelectedMaterialProperties(SceneManager& sceneManager, const MaterialProperties& properties, bool& outAlphaModeChanged);

	const MaterialPickSelection& selection() const { return selection_; }
	Material* resolveSelectedMaterial(SceneManager& sceneManager) const;
	const Material* resolveSelectedMaterial(const SceneManager& sceneManager) const;

private:
	MaterialPickSelection selection_{};
};
