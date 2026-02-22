#pragma once

#include "gltfShaderStruct.h"
#include <array>

struct ConstantValue
{
	enum ConstantId : uint32_t {
		kTonemap = 0,
		kUseIbl,
		kUsePunctual,
		kDebug,
		kUseSkeleton,
		kShadowMode,
		kCount
	};

	std::array<int, kCount> values = {
		TONEMAP_KHR_PBR_NEUTRAL,
		1,
		1,
		0,
		0,
		SHADOW_MODE_PCF
	};

	int& toneMap() { return values[kTonemap]; }
	const int& toneMap() const { return values[kTonemap]; }
	int& useIbl() { return values[kUseIbl]; }
	const int& useIbl() const { return values[kUseIbl]; }
	int& usePunctual() { return values[kUsePunctual]; }
	const int& usePunctual() const { return values[kUsePunctual]; }
	int& debugChannel() { return values[kDebug]; }
	const int& debugChannel() const { return values[kDebug]; }
	int& useSkeleton() { return values[kUseSkeleton]; }
	const int& useSkeleton() const { return values[kUseSkeleton]; }
	int& shadowMode() { return values[kShadowMode]; }
	const int& shadowMode() const { return values[kShadowMode]; }

	const int* data() const { return values.data(); }
	uint32_t byteSize() const { return static_cast<uint32_t>(values.size() * sizeof(int)); }

	ConstantValue withToneMap(int toneMapValue) const {
		ConstantValue copy = *this;
		copy.toneMap() = toneMapValue;
		return copy;
	}

	struct Hash {
		size_t operator()(const ConstantValue& cv) const {
			size_t hashValue = 0;
			for (int v : cv.values) {
				hashValue ^= std::hash<int>{}(v) + 0x9e3779b9 + (hashValue << 6) + (hashValue >> 2);
			}
			return hashValue;
		}
	};

	bool operator==(const ConstantValue& other) const { return values == other.values; }
	bool operator!=(const ConstantValue& other) const { return !(*this == other); }
	bool operator<(const ConstantValue& other) const { return values < other.values; }
};
