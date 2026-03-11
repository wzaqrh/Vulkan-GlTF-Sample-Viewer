#pragma once
#include <cstdint>

namespace gltfviewer
{
	static constexpr uint32_t kMaxFramesInFlight = 2u;
}

#define GLTF_SHADOW_CASCADE_CLIP_MODE_FAST 0
#define GLTF_SHADOW_CASCADE_CLIP_MODE_PRECISE 1

#ifndef GLTF_SHADOW_CASCADE_CLIP_MODE
#define GLTF_SHADOW_CASCADE_CLIP_MODE GLTF_SHADOW_CASCADE_CLIP_MODE_FAST
#endif
