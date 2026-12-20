// SPDX-License-Identifier: MIT
#include "ocf/rhi/vulkan/VulkanBuffer.h"

#include <vk_mem_alloc.h>

#include <cstring>
#include <utility>

namespace ocf::rhi {

VulkanBuffer::VulkanBuffer(VulkanBuffer&& rhs) noexcept
    : m_allocator(std::exchange(rhs.m_allocator, nullptr))
    , m_allocation(std::exchange(rhs.m_allocation, nullptr))
    , m_buffer(std::exchange(rhs.m_buffer, VK_NULL_HANDLE))
    , m_mappedData(std::exchange(rhs.m_mappedData, nullptr))
    , m_size(std::exchange(rhs.m_size, 0))
    , m_accessFlags(std::exchange(rhs.m_accessFlags, VK_ACCESS_NONE))
{
}

VulkanBuffer& VulkanBuffer::operator=(VulkanBuffer&& rhs) noexcept
{
    if (this != &rhs) {
        destroy();
        m_allocator = std::exchange(rhs.m_allocator, nullptr);
        m_allocation = std::exchange(rhs.m_allocation, nullptr);
        m_buffer = std::exchange(rhs.m_buffer, VK_NULL_HANDLE);
        m_mappedData = std::exchange(rhs.m_mappedData, nullptr);
        m_size = std::exchange(rhs.m_size, 0);
        m_accessFlags = std::exchange(rhs.m_accessFlags, VK_ACCESS_NONE);
    }
    return *this;
}

bool VulkanBuffer::create(VmaAllocator allocator, const VulkanBufferDesc& desc)
{
    destroy();

    VmaAllocationCreateInfo allocCreateInfo{};
    switch (desc.memoryUsage) {
    case VulkanMemoryUsage::GpuOnly:
        allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
        break;
    case VulkanMemoryUsage::Upload:
        allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO;
        allocCreateInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT
                              | VMA_ALLOCATION_CREATE_MAPPED_BIT;
        break;
    case VulkanMemoryUsage::Readback:
        allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO;
        allocCreateInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT
                              | VMA_ALLOCATION_CREATE_MAPPED_BIT;
        break;
    }

    const VkBufferCreateInfo createInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = desc.size,
        .usage = desc.usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };

    VmaAllocationInfo allocInfo{};
    const VkResult result = vmaCreateBuffer(allocator, &createInfo, &allocCreateInfo, &m_buffer,
                                            &m_allocation, &allocInfo);
    if (result != VK_SUCCESS) {
        m_buffer = VK_NULL_HANDLE;
        m_allocation = nullptr;
        return false;
    }

    m_allocator = allocator;
    m_mappedData = (desc.memoryUsage == VulkanMemoryUsage::GpuOnly) ? nullptr
                                                                     : allocInfo.pMappedData;
    m_size = desc.size;
    m_accessFlags = VK_ACCESS_NONE;
    return true;
}

void VulkanBuffer::destroy() noexcept
{
    if (m_buffer != VK_NULL_HANDLE || m_allocation != nullptr) {
        vmaDestroyBuffer(m_allocator, m_buffer, m_allocation);
    }
    m_allocator = nullptr;
    m_allocation = nullptr;
    m_buffer = VK_NULL_HANDLE;
    m_mappedData = nullptr;
    m_size = 0;
    m_accessFlags = VK_ACCESS_NONE;
}

bool VulkanBuffer::write(const void* data, VkDeviceSize size, VkDeviceSize offset)
{
    if (m_mappedData == nullptr || offset > m_size || size > m_size - offset) {
        return false;
    }

    std::memcpy(static_cast<uint8_t*>(m_mappedData) + offset, data, static_cast<size_t>(size));
    // Does nothing for HOST_COHERENT memory
    vmaFlushAllocation(m_allocator, m_allocation, offset, size);
    return true;
}

VkDescriptorBufferInfo VulkanBuffer::getDescriptorInfo() const noexcept
{
    return VkDescriptorBufferInfo{
        .buffer = m_buffer,
        .offset = 0,
        .range = m_size,
    };
}

} // namespace ocf::rhi
