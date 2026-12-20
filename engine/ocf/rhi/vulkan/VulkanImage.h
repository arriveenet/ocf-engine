// SPDX-License-Identifier: MIT
#pragma once

#include "ocf/rhi/vulkan/VulkanMemoryAllocator.h"

#include <vulkan/vulkan.h>

#include <cstdint>
#include <memory>

namespace ocf::rhi {

struct VulkanImageDesc {
    VkExtent2D extent{};
    VkFormat format = VK_FORMAT_UNDEFINED;
    uint32_t mipLevels = 1;
    VkImageUsageFlags usage = 0;
};

/**
 * A 2D VkImage, its VMA allocation and a view of all its mip levels. A depth format makes a depth
 * image. Attachments get dedicated memory, sampled images are suballocated.
 *
 * Shared through std::shared_ptr: a texture, the render targets drawing into it and the device
 * (for the depth buffer) can hold the same image. The layout and the access of the last use are
 * tracked here for the barriers.
 */
class VulkanImage {
public:
    /** Returns nullptr on failure */
    static std::shared_ptr<VulkanImage> create(VkDevice device, VmaAllocator allocator,
                                               const VulkanImageDesc& desc);

    VulkanImage() noexcept = default;
    ~VulkanImage() { destroy(); }

    VulkanImage(const VulkanImage&) = delete;
    VulkanImage& operator=(const VulkanImage&) = delete;

    bool init(VkDevice device, VmaAllocator allocator, const VulkanImageDesc& desc);
    void destroy() noexcept;

    VkImage getImage() const noexcept { return m_image; }
    VkImageView getImageView() const noexcept { return m_imageView; }

    VkFormat getFormat() const noexcept { return m_format; }
    VkExtent2D getExtent() const noexcept { return m_extent; }
    uint32_t getMipmapCount() const noexcept { return m_mipLevels; }
    VkImageUsageFlags getUsage() const noexcept { return m_usage; }
    VkImageSubresourceRange getSubresourceRange() const noexcept { return m_subresourceRange; }

    void setLayout(VkImageLayout layout) noexcept { m_layout = layout; }
    VkImageLayout getLayout() const noexcept { return m_layout; }

    void setAccessFlags(VkAccessFlags flags) noexcept { m_accessFlags = flags; }
    VkAccessFlags getAccessFlags() const noexcept { return m_accessFlags; }

private:
    VkDevice m_device = VK_NULL_HANDLE;
    VmaAllocator m_allocator = nullptr;
    VmaAllocation m_allocation = nullptr;
    VkImage m_image = VK_NULL_HANDLE;
    VkImageView m_imageView = VK_NULL_HANDLE;

    VkFormat m_format = VK_FORMAT_UNDEFINED;
    VkExtent2D m_extent{};
    uint32_t m_mipLevels = 0;
    VkImageUsageFlags m_usage = 0;
    VkImageSubresourceRange m_subresourceRange{};

    VkImageLayout m_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkAccessFlags m_accessFlags = VK_ACCESS_NONE;
};

} // namespace ocf::rhi
