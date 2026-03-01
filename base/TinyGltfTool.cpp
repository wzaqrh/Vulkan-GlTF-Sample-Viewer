#include "TinyGltfTool.h"
#include "stb_image.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cstring>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

namespace
{

struct PendingCompressedImage
{
	int imageIndex = -1;
	int width = 0;
	int height = 0;
	int outputComponent = 0;
	std::vector<unsigned char> compressed;
};

class AsyncImageCapture
{
public:
	void push(PendingCompressedImage&& pending)
	{
		std::lock_guard<std::mutex> lock(mutex_);
		pending_.emplace_back(std::move(pending));
	}

	std::vector<PendingCompressedImage> takeAll()
	{
		std::vector<PendingCompressedImage> out;
		std::lock_guard<std::mutex> lock(mutex_);
		out.swap(pending_);
		return out;
	}

	bool forceRgba = true;
	uint32_t maxDecodeWorkers = 4u;

private:
	std::mutex mutex_;
	std::vector<PendingCompressedImage> pending_;
};

bool IsAsciiGltf(const std::string& filename)
{
	const size_t dotPos = filename.find_last_of('.');
	if (dotPos == std::string::npos) return false;
	std::string ext = filename.substr(dotPos + 1);
	std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	return ext == "gltf";
}

bool CaptureImageForAsyncDecode(
	tinygltf::Image* image,
	int imageIndex,
	std::string* error,
	std::string* warning,
	int reqWidth,
	int reqHeight,
	const unsigned char* bytes,
	int size,
	void* userData)
{
	(void)warning;
	(void)reqWidth;
	(void)reqHeight;

	auto* capture = reinterpret_cast<AsyncImageCapture*>(userData);
	if (!capture || !image || !bytes || size <= 0) {
		if (error) *error += "TinyGltfTool invalid image loader arguments.\n";
		return false;
	}

	int width = 0;
	int height = 0;
	int component = 0;
	if (!stbi_info_from_memory(bytes, size, &width, &height, &component) || width <= 0 || height <= 0) {
		return tinygltf::LoadImageData(image, imageIndex, error, warning, reqWidth, reqHeight, bytes, size, nullptr);
	}

	const int outputComponent = capture->forceRgba ? 4 : component;
	const size_t outputSize = static_cast<size_t>(width) * static_cast<size_t>(height) * static_cast<size_t>(outputComponent);
	image->width = width;
	image->height = height;
	image->component = outputComponent;
	image->bits = 8;
	image->pixel_type = TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE;
	image->image.resize(outputSize);

	PendingCompressedImage pending;
	pending.imageIndex = imageIndex;
	pending.width = width;
	pending.height = height;
	pending.outputComponent = outputComponent;
	pending.compressed.assign(bytes, bytes + size);
	capture->push(std::move(pending));
	return true;
}

bool DecodeOneImage(tinygltf::Model& model, const PendingCompressedImage& pending, std::string& localError)
{
	if (pending.imageIndex < 0 || pending.imageIndex >= static_cast<int>(model.images.size())) {
		localError = "TinyGltfTool image index out of range.\n";
		return false;
	}

	tinygltf::Image& dst = model.images[pending.imageIndex];
	int decodeWidth = 0;
	int decodeHeight = 0;
	int decodeComponent = 0;
	const int desiredComponent = (pending.outputComponent == 4) ? 4 : 0;
	unsigned char* decoded = stbi_load_from_memory(
		pending.compressed.data(),
		static_cast<int>(pending.compressed.size()),
		&decodeWidth,
		&decodeHeight,
		&decodeComponent,
		desiredComponent);

	if (!decoded) {
		localError = "TinyGltfTool stbi_load_from_memory failed.\n";
		return false;
	}

	bool ok = true;
	const int actualComponent = (desiredComponent == 0) ? decodeComponent : desiredComponent;
	const size_t actualSize = static_cast<size_t>(decodeWidth) * static_cast<size_t>(decodeHeight) * static_cast<size_t>(actualComponent);
	if (decodeWidth != pending.width || decodeHeight != pending.height || actualComponent != pending.outputComponent) {
		ok = false;
		localError = "TinyGltfTool decoded image dimensions mismatch.\n";
	}

	if (ok) {
		dst.width = decodeWidth;
		dst.height = decodeHeight;
		dst.component = actualComponent;
		dst.bits = 8;
		dst.pixel_type = TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE;
		dst.image.resize(actualSize);
		std::memcpy(dst.image.data(), decoded, actualSize);
	}

	stbi_image_free(decoded);
	return ok;
}

bool DecodeImagesParallel(
	tinygltf::Model& model,
	std::vector<PendingCompressedImage>&& pendingList,
	std::function<void(float)> progress,
	std::string& error,
	uint32_t maxDecodeWorkers)
{
	if (pendingList.empty()) {
		if (progress) progress(1.0f);
		return true;
	}

	const uint32_t hwThreads = std::max(1u, std::thread::hardware_concurrency());
	const uint32_t workerCount = std::max(1u, std::min<uint32_t>(hwThreads, std::min<uint32_t>(maxDecodeWorkers, static_cast<uint32_t>(pendingList.size()))));
	std::atomic<size_t> nextIndex{ 0 };
	std::atomic<size_t> doneCount{ 0 };
	std::atomic<bool> decodeFailed{ false };
	std::mutex errorMutex;
	std::vector<std::thread> workers;
	workers.reserve(workerCount);

	for (uint32_t i = 0; i < workerCount; ++i) {
		workers.emplace_back([&]() {
			for (;;) {
				const size_t idx = nextIndex.fetch_add(1, std::memory_order_relaxed);
				if (idx >= pendingList.size()) break;

				std::string localError;
				if (!DecodeOneImage(model, pendingList[idx], localError)) {
					decodeFailed.store(true, std::memory_order_relaxed);
					if (!localError.empty()) {
						std::lock_guard<std::mutex> lock(errorMutex);
						error += localError;
					}
				}
				doneCount.fetch_add(1, std::memory_order_relaxed);
			}
		});
	}

	if (progress) {
		const float totalCount = static_cast<float>(pendingList.size());
		while (doneCount.load(std::memory_order_relaxed) < pendingList.size()) {
			const float p = static_cast<float>(doneCount.load(std::memory_order_relaxed)) / totalCount;
			progress(std::clamp(p, 0.0f, 1.0f));
			std::this_thread::sleep_for(std::chrono::milliseconds(16));
		}
		progress(1.0f);
	}

	for (auto& worker : workers) {
		if (worker.joinable()) worker.join();
	}

	return !decodeFailed.load(std::memory_order_relaxed);
}

} // namespace

bool TinyGltfTool::loadModelFromFile(
	tinygltf::Model& gltfModel,
	const std::string& filename,
	bool loadImageAsync,
	std::function<void(float)> progress)
{
	gltfModel = tinygltf::Model();

	tinygltf::TinyGLTF gltfContext;
	AsyncImageCapture imageCapture;
	if (loadImageAsync) gltfContext.SetImageLoader(CaptureImageForAsyncDecode, &imageCapture);

	std::string error;
	std::string warning;
	bool loaded = false;
	if (IsAsciiGltf(filename)) {
		loaded = gltfContext.LoadASCIIFromFile(&gltfModel, &error, &warning, filename);
	}
	else {
		loaded = gltfContext.LoadBinaryFromFile(&gltfModel, &error, &warning, filename);
	}

	if (!warning.empty()) std::cerr << warning << std::endl;
	if (!loaded) {
		if (!error.empty()) std::cerr << error << std::endl;
		return false;
	}

	if (!loadImageAsync) return true;

	bool decodeOk = DecodeImagesParallel(gltfModel, imageCapture.takeAll(), progress, error, imageCapture.maxDecodeWorkers);
	if (!decodeOk) {
		if (!error.empty()) std::cerr << error << std::endl;
		return false;
	}
	return true;
}

