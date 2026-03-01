#pragma once

#include <functional>
#include <string>

#ifndef TINYGLTF_NO_STB_IMAGE_WRITE
#define TINYGLTF_NO_STB_IMAGE_WRITE
#endif
#include "tiny_gltf.h"

class TinyGltfTool
{
public:
	static bool loadModelFromFile(
		tinygltf::Model& gltfModel,
		const std::string& filename,
		bool loadImageAsync = true,
		std::function<void(float)> progress = nullptr);
};
