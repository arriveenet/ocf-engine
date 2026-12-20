// SPDX-License-Identifier: MIT
#include "ocf/rhi/vulkan/VulkanImage.h"

#include "ocf/rhi/vulkan/VulkanUtility.h"

#include <vk_mem_alloc.h>

namespace ocf::rhi {

std::shared_ptr<VulkanImage> VulkanImage::create(VkDevice device, VmaAllocator allocator,
                                                 const VulkanImageDesc& desc)
{
    auto image = std::make_shared<VulkanImage>();
    if (!image->init(device, allocator, desc)) {
        return nullptr;
    }
    return image;
}

bool VulkanImage::init(VkDevice device, VmaAllocator allocator, const VulkanImageDesc& desc)
{
    destroy();

    m_device = device;
    m_allocator = allocator;
    m_format = desc.format;
    m_extent = desc.extent;
    m_mipLevels = desc.mipLevels;
    m_usage = desc.usage;

    const VkImageCreateInfo createInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = desc.format,
        .extent = {desc.extent.width, desc.extent.height, 1},
        .mipLevels = desc.mipLevels,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = desc.usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };

    // Render targets (e.g. the depth buffer, recreated with the swapchain) get their own memory
    const bool isAttachment = (desc.usage & (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                                             VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)) != 0;
    const VmaAllocationCreateInfo allocCreateInfo{
        .flags = isAttachment ? VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT
                              : VmaAllocationCreateFlags{0},
        .usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
        .requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
    };

    if (vmaCreateImage(m_allocator, &createInfo, &allocCreateInfo, &m_image, &m_allocation,
                       nullptr) != VK_SUCCESS) {
        m_image = VK_NULL_HANDLE;
        m_allocation = nullptr;
        return false;
    }

    const VkImageAspectFlags aspectMask = VulkanUtility::isDepthFormat(desc.format)
                                              ? VK_IMAGE_ASPECT_DEPTH_BIT
                                              : VK_IMAGE_ASPECT_COLOR_BIT;
    m_subresourceRange = {
        .aspectMask = aspectMask,
        .baseMipLevel = 0,
        .levelCount = desc.mipLevels,
        .baseArrayLayer = 0,
        .layerCount = 1,
    };

    const VkImageViewCreateInfo viewCreateInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = m_image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = desc.format,
        .subresourceRange = m_subresourceRange,
    };
    if (vkCreateImageView(m_device, &viewCreateInfo, nullptr, &m_imageView) != VK_SUCCESS) {
        m_imageView = VK_NULL_HANDLE;
        destroy();
        return false;
    }

    return true;
}

void VulkanImage::destroy() noexcept
{
    if (m_imageView != VK_NULL_HANDLE) {
        vkDestroyImageView(m_device, m_imageView, nullptr);
        m_imageView = VK_NULL_HANDLE;
    }
    if (m_image != VK_NULL_HANDLE || m_allocation != nullptr) {
        vmaDestroyImage(m_allocator, m_image, m_allocation);
        m_image = VK_NULL_HANDLE;
        m_allocation = nullptr;
    }
    m_layout = VK_IMAGE_LAYOUT_UNDEFINED;
    m_accessFlags = VK_ACCESS_NONE;
}

} // namespace ocf::rhi
