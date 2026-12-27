// SPDX-License-Identifier: MIT
#pragma once

// Forward declarations of the Vulkan Memory Allocator handles, so that engine headers do not
// need vk_mem_alloc.h (vkmemalloc is a private dependency of the engine).
// They match the VK_DEFINE_HANDLE declarations in vk_mem_alloc.h.
struct VmaAllocator_T;
struct VmaAllocation_T;
using VmaAllocator = VmaAllocator_T*;
using VmaAllocation = VmaAllocation_T*;
