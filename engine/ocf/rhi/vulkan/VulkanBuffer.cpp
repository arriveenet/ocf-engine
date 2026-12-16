// SPDX-License-Identifier: MIT
#include "ocf/rhi/vulkan/VulkanBuffer.h"

#include <vk_mem_alloc.h>

namespace ocf::rhi {

template <typename T>
void BufferResource<T>::cleanup()
{
    if (m_buffer != VK_NULL_HANDLE || m_allocation != nullptr) {
        vmaDestroyBuffer(m_allocator, m_buffer, m_allocation);
        m_buffer = VK_NULL_HANDLE;
        m_allocation = nullptr;
    }
    m_mappedData = nullptr;
    m_size = 0;
}

template <typename T>
void* BufferResource<T>::map()
{
    return m_mappedData;
}

template <typename T>
void BufferResource<T>::unmap()
{
    // Host-visible buffers are persistently mapped and HOST_COHERENT, so there is nothing to do
}

template <typename T>
VkDescriptorBufferInfo BufferResource<T>::getDescriptorInfo() const
{
    return VkDescriptorBufferInfo{
        .buffer = m_buffer,
        .offset = 0,
        .range = m_size
    };
}

template <typename T>
bool BufferResource<T>::createBuffer(const VkBufferCreateInfo& createInfo,
                                     VkMemoryPropertyFlags memProps)
{
    const bool hostVisible = (memProps & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0;

    VmaAllocationCreateInfo allocCreateInfo{};
    if (hostVisible) {
        // Written sequentially from the CPU (memcpy) and kept mapped
        allocCreateInfo.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT
                              | VMA_ALLOCATION_CREATE_MAPPED_BIT;
        allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO;
    } else {
        allocCreateInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    }
    // Keep the properties the callers rely on (e.g. HOST_COHERENT, so that no flush is needed)
    allocCreateInfo.requiredFlags = memProps;

    VmaAllocationInfo allocInfo{};
    const VkResult result = vmaCreateBuffer(m_allocator, &createInfo, &allocCreateInfo, &m_buffer,
                                            &m_allocation, &allocInfo);
    if (result != VK_SUCCESS) {
        m_buffer = VK_NULL_HANDLE;
        m_allocation = nullptr;
        return false;
    }

    m_mappedData = hostVisible ? allocInfo.pMappedData : nullptr;
    m_size = createInfo.size;
    m_memProps = memProps;

    return true;
}

VulkanVertexBuffer::VulkanVertexBuffer(VmaAllocator allocator, Handle<RHIVertexBufferInfo> vbih)
    : BufferResource(allocator)
    , vbih(vbih)
{
}

bool VulkanVertexBuffer::initialize(VkDeviceSize size, VkMemoryPropertyFlags memProps)
{
    VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    setAccessFlags(VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT);
    return createBuffer(bufferInfo, memProps);
}

VulkanIndexBuffer::VulkanIndexBuffer(VmaAllocator allocator)
    : BufferResource(allocator)
{
}

bool VulkanIndexBuffer::initialize(VkDeviceSize size, VkMemoryPropertyFlags memProps)
{
    VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    setAccessFlags(VK_ACCESS_INDEX_READ_BIT);
    return createBuffer(bufferInfo, memProps);
}

StagingBuffer::StagingBuffer()
{
}

bool StagingBuffer::initialize(VmaAllocator allocator, VkDeviceSize size)
{
    m_allocator = allocator;

    VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    VkMemoryPropertyFlags memProps =
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    setAccessFlags(VK_ACCESS_HOST_WRITE_BIT);
    return createBuffer(bufferInfo, memProps);
}

bool UniformBuffer::initialize(VmaAllocator allocator, VkDeviceSize size)
{
    m_allocator = allocator;

    VkBufferCreateInfo bufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
    };
    VkMemoryPropertyFlags memProps =
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    setAccessFlags(VK_ACCESS_SHADER_READ_BIT);
    return createBuffer(bufferInfo, memProps);
}

template class BufferResource<VulkanVertexBuffer>;
template class BufferResource<VulkanIndexBuffer>;
template class BufferResource<StagingBuffer>;
template class BufferResource<UniformBuffer>;

} // namespace ocf::rhi
