// SPDX-License-Identifier: MIT

// The single translation unit that compiles the Vulkan Memory Allocator implementation.
// Every other file includes vk_mem_alloc.h without VMA_IMPLEMENTATION.

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4100) // Unreferenced parameter
#pragma warning(disable : 4189) // Local variable initialized but not referenced
#pragma warning(disable : 4324) // Structure padded due to alignment specifier
#endif

#define VMA_IMPLEMENTATION
#include <vk_mem_alloc.h>

#if defined(_MSC_VER)
#pragma warning(pop)
#endif
