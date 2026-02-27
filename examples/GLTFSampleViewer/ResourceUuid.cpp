#include "ResourceUuid.h"

gltfviewer::Uuid createResourceUuid()
{
	static thread_local std::mt19937 randomEngine(std::random_device{}());
	static thread_local uuids::uuid_random_generator generator(randomEngine);
	return generator();
}
