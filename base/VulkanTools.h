/*
* Assorted Vulkan helper functions
*
* Copyright (C) 2016 by Sascha Willems - www.saschawillems.de
*
* This code is licensed under the MIT license (MIT) (http://opensource.org/licenses/MIT)
*/

#pragma once

#include "vulkan/vulkan.h"
#include "VulkanInitializers.hpp"

#include <math.h>
#include <stdlib.h>
#include <string>
#include <cstring>
#include <fstream>
#include <assert.h>
#include <stdio.h>
#include <vector>
#include <iostream>
#include <stdexcept>
#include <fstream>
#include <algorithm>
#if defined(_WIN32)
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#elif defined(__ANDROID__)
#include "VulkanAndroid.h"
#include <android/asset_manager.h>
#endif

// Custom define for better code readability
#define VK_FLAGS_NONE 0
// Default fence timeout in nanoseconds
#define DEFAULT_FENCE_TIMEOUT 100000000000

// Macro to check and display Vulkan return results
#if defined(__ANDROID__)
#define VK_CHECK_RESULT(f)																				\
{																										\
	VkResult res = (f);																					\
	if (res != VK_SUCCESS)																				\
	{																									\
		LOGE("Fatal : VkResult is \" %s \" in %s at line %d", vks::tools::errorString(res).c_str(), __FILE__, __LINE__); \
		assert(res == VK_SUCCESS);																		\
	}																									\
}
#else
#define VK_CHECK_RESULT(f)																				\
{																										\
	VkResult res = (f);																					\
	if (res != VK_SUCCESS)																				\
	{																									\
		std::cout << "Fatal : VkResult is \"" << vks::tools::errorString(res) << "\" in " << __FILE__ << " at line " << __LINE__ << "\n"; \
		assert(res == VK_SUCCESS);																		\
	}																									\
}
#endif


#define vkSafeDestroySampler(device, sampler, ...) \
do { \
	if ((device) && (sampler)) { \
		vkDestroySampler(device, sampler, nullptr); \
	} \
	sampler = VK_NULL_HANDLE; \
} while (0)
#define vkSafeDestroySemaphore(device, semaphore, ...) \
do { \
	if ((device) && (semaphore)) { \
		vkDestroySemaphore(device, semaphore, nullptr); \
	} \
	semaphore = VK_NULL_HANDLE; \
} while (0)
#define vkSafeDestroyImageView(device, view, ...) \
do { \
	if ((device) && (view)) { \
		vkDestroyImageView(device, view, nullptr); \
	} \
	view = VK_NULL_HANDLE; \
} while (0)
#define vkSafeDestroyImage(device, image, ...) \
do { \
	if ((device) && (image)) { \
		vkDestroyImage(device, image, nullptr); \
	} \
	image = VK_NULL_HANDLE; \
} while (0)
#define vkSafeDestroyBuffer(device, buffer, ...) \
do { \
	if ((device) && (buffer)) { \
		vkDestroyBuffer(device, buffer, nullptr); \
	} \
	buffer = VK_NULL_HANDLE; \
} while (0)
#define vkSafeFreeMemory(device, memory, ...) \
do { \
	if ((device) && (memory)) { \
		vkFreeMemory(device, memory, nullptr); \
	} \
	memory = VK_NULL_HANDLE; \
} while (0)
#define vkSafeFreeDescriptorSets(device, dsPool, dsCount, descriptorSet) \
do { \
	if ((device) && (dsPool) && (descriptorSet)) { \
		vkFreeDescriptorSets(device, dsPool, dsCount, &descriptorSet); \
	} \
	descriptorSet = VK_NULL_HANDLE; \
} while (0)
#define vkSafeDestroyDescriptorSetLayout(device, dsLayout, ...) \
do { \
	if ((device) && (dsLayout)) { \
		vkDestroyDescriptorSetLayout(device, dsLayout, nullptr); \
	} \
	dsLayout = VK_NULL_HANDLE; \
} while (0)
#define vkSafeDestroyPipelineLayout(device, pipeLayout, ...) \
do { \
	if ((device) && (pipeLayout)) { \
		vkDestroyPipelineLayout(device, pipeLayout, nullptr); \
	} \
	pipeLayout = VK_NULL_HANDLE; \
} while (0)
#define vkSafeDestroyPipeline(device, pipe, ...) \
do { \
	if ((device) && (pipe)) { \
		vkDestroyPipeline(device, pipe, nullptr); \
	} \
	pipe = VK_NULL_HANDLE; \
} while (0)
#define vkSafeDestroyRenderPass(device, renderPass, ...) \
do { \
	if ((device) && (renderPass)) { \
		vkDestroyRenderPass(device, renderPass, nullptr); \
	} \
	renderPass = VK_NULL_HANDLE; \
} while (0)
#define vkSafeDestroyFramebuffer(device, framebuffer, ...) \
do { \
	if ((device) && (framebuffer)) { \
		vkDestroyFramebuffer(device, framebuffer, nullptr); \
	} \
	framebuffer = VK_NULL_HANDLE; \
} while (0)

const std::string getAssetPath();
const std::string getModelAssetPath();
const std::string getEnviromentAssetPath();
const std::string getShaderBasePath();

namespace vks
{
	namespace tools
	{
		/** @brief Setting this path chnanges the place where the samples looks for assets and shaders */
		extern std::string resourcePath;

		/** @brief Disable message boxes on fatal errors */
		extern bool errorModeSilent;

		/** @brief Returns an error code as a string */
		std::string errorString(VkResult errorCode);

		/** @brief Returns the device type as a string */
		std::string physicalDeviceTypeString(VkPhysicalDeviceType type);

		// Selected a suitable supported depth format starting with 32 bit down to 16 bit
		// Returns false if none of the depth formats in the list is supported by the device
		VkBool32 getSupportedDepthFormat(VkPhysicalDevice physicalDevice, VkFormat *depthFormat);
		// Same as getSupportedDepthFormat but will only select formats that also have stencil
		VkBool32 getSupportedDepthStencilFormat(VkPhysicalDevice physicalDevice, VkFormat* depthStencilFormat);

		// Returns true a given format support LINEAR filtering
		VkBool32 formatIsFilterable(VkPhysicalDevice physicalDevice, VkFormat format, VkImageTiling tiling);
		// Returns true if a given format has a stencil part
		VkBool32 formatHasStencil(VkFormat format);
		VkFormat formatConvertToSRGB(VkFormat format);

		// Put an image memory barrier for setting an image layout on the sub resource into the given command buffer
		void setImageLayout(
			VkCommandBuffer cmdbuffer,
			VkImage image,
			VkImageLayout oldImageLayout,
			VkImageLayout newImageLayout,
			VkImageSubresourceRange subresourceRange,
			VkPipelineStageFlags srcStageMask = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
			VkPipelineStageFlags dstStageMask = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT);
		// Uses a fixed sub resource layout with first mip level and layer
		void setImageLayout(
			VkCommandBuffer cmdbuffer,
			VkImage image,
			VkImageAspectFlags aspectMask,
			VkImageLayout oldImageLayout,
			VkImageLayout newImageLayout,
			VkPipelineStageFlags srcStageMask = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
			VkPipelineStageFlags dstStageMask = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT);

		/** @brief Insert an image memory barrier into the command buffer */
		void insertImageMemoryBarrier(
			VkCommandBuffer cmdbuffer,
			VkImage image,
			VkAccessFlags srcAccessMask,
			VkAccessFlags dstAccessMask,
			VkImageLayout oldImageLayout,
			VkImageLayout newImageLayout,
			VkPipelineStageFlags srcStageMask,
			VkPipelineStageFlags dstStageMask,
			VkImageSubresourceRange subresourceRange);

		// Display error message and exit on fatal error
		void exitFatal(const std::string& message, int32_t exitCode);
		void exitFatal(const std::string& message, VkResult resultCode);

		// Load a SPIR-V shader (binary)
#if defined(__ANDROID__)
		VkShaderModule loadShader(AAssetManager* assetManager, const char *fileName, VkDevice device);
#else
		VkShaderModule loadShader(const char *fileName, VkDevice device);
#endif

		/** @brief Checks if a file exists */
		bool fileExists(const std::string &filename);

		uint32_t alignedSize(uint32_t value, uint32_t alignment);
		VkDeviceSize alignedVkSize(VkDeviceSize value, VkDeviceSize alignment);

		std::string getFileNameExtension(const std::string& filename);
	}
}
