// SPDX-License-Identifier: MIT
#pragma once

#include "ocf/rhi/vulkan/VulkanMemoryAllocator.h"

#include <vulkan/vulkan.h>

#include <cstdint>

namespace ocf::rhi {

/** Where the memory of a buffer lives and how the CPU accesses it */
enum class VulkanMemoryUsage : uint8_t {
    GpuOnly,  ///< Device local, written by transfers: vertex and index buffers
    Upload,   ///< Written by the CPU and read by the GPU, persistently mapped: staging, uniforms
    Readback, ///< Written by the GPU and read by the CPU, persistently mapped
};

struct VulkanBufferDesc {
    VkDeviceSize size = 0;
    VkBufferUsageFlags usage = 0;
    VulkanMemoryUsage memoryUsage = VulkanMemoryUsage::GpuOnly;
};

/**
 * A VkBuffer and its VMA allocation. Move-only, destroyed with its owner: the handle objects of
 * the device (VulkanVertexBuffer, VulkanIndexBuffer, VulkanBufferObject) hold it by value.
 */
class VulkanBuffer {
public:
    VulkanBuffer() noexcept = default;
    ~VulkanBuffer() { destroy(); }

    VulkanBuffer(const VulkanBuffer&) = delete;
    VulkanBuffer& operator=(const VulkanBuffer&) = delete;
    VulkanBuffer(VulkanBuffer&& rhs) noexcept;
    VulkanBuffer& operator=(VulkanBuffer&& rhs) noexcept;

    bool create(VmaAllocator allocator, const VulkanBufferDesc& desc);
    void destroy() noexcept;

    bool isValid() const noexcept { return m_buffer != VK_NULL_HANDLE; }

    VkBuffer getBuffer() const noexcept { return m_buffer; }
    VkDeviceSize getSize() const noexcept { return m_size; }

    /** The CPU can write the memory directly: Upload and Readback buffers */
    bool isHostVisible() const noexcept { return m_mappedData != nullptr; }
    void* getMappedData() const noexcept { return m_mappedData; }

    /**
     * Copies data into a host-visible buffer and flushes it when the memory is not coherent.
     * Fails for GpuOnly buffers (use the resource uploader) and out-of-range writes.
     */
    bool write(const void* data, VkDeviceSize size, VkDeviceSize offset = 0);

    VkDescriptorBufferInfo getDescriptorInfo() const noexcept;

    /** The access of the last write, used as the source of the next barrier */
    void setAccessFlags(VkAccessFlags flags) noexcept { m_accessFlags = flags; }
    VkAccessFlags getAccessFlags() const noexcept { return m_accessFlags; }

private:
    VmaAllocator m_allocator = nullptr;
    VmaAllocation m_allocation = nullptr;
    VkBuffer m_buffer = VK_NULL_HANDLE;
    void* m_mappedData = nullptr;
    VkDeviceSize m_size = 0;
    VkAccessFlags m_accessFlags = VK_ACCESS_NONE;
};

} // namespace ocf::rhi
