// SPDX-License-Identifier: MIT
#include "ocf/rhi/vulkan/resource/ImageResource.h"

#include "ocf/rhi/vulkan/VulkanUtility.h"

#include <vk_mem_alloc.h>
#include <vulkan/vulkan_core.h>

namespace ocf::rhi {

template <typename T>
bool ImageResource<T>::createImage(const VkImageCreateInfo& createInfo, bool dedicated)
{
    VmaAllocationCreateInfo allocCreateInfo{
        .flags = dedicated ? VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT
                           : VmaAllocationCreateFlags{0},
        .usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
        .requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
    };

    const VkResult result =
        vmaCreateImage(m_allocator, &createInfo, &allocCreateInfo, &m_image, &m_allocation, nullptr);
    if (result != VK_SUCCESS) {
        m_image = VK_NULL_HANDLE;
        m_allocation = nullptr;
        return false;
    }
    return true;
}

template <typename T>
void ImageResource<T>::destroyImage()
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
}

void DepthBuffer::cleanup()
{
    destroyImage();
}

bool DepthBuffer::initalize(VkDevice device, VmaAllocator allocator, VkExtent2D extent,
                            VkFormat depthFormat)
{
    m_device = device;
    m_allocator = allocator;
    m_format = depthFormat;
    m_extent = extent;
    m_mipLevels = 1;

    VkImageCreateInfo createInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = m_format,
        .extent = {extent.width, extent.height, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };

    // The depth buffer is a render target, recreated with the swapchain
    if (!createImage(createInfo, true)) {
        return false;
    }

    m_subresourceRange = {
        .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
        .baseMipLevel = 0,
        .levelCount = createInfo.mipLevels,
        .baseArrayLayer = 0,
        .layerCount = 1,
    };

    VkImageViewCreateInfo viewCreateInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = m_image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = createInfo.format,
        .subresourceRange = m_subresourceRange,
    };
    if (vkCreateImageView(m_device, &viewCreateInfo, nullptr, &m_imageView) != VK_SUCCESS) {
        return false;
    }

    return true;
}

void Texture2D::cleanup()
{
    destroyImage();
}

bool Texture2D::initalize(VkDevice device, VmaAllocator allocator, VkExtent2D extent,
                          VkFormat format, uint32_t mipLevels, VkImageUsageFlags usage)
{
    m_device = device;
    m_allocator = allocator;
    m_extent = extent;
    m_format = format;
    m_mipLevels = mipLevels;

    VkImageCreateInfo createInfo {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = m_format,
        .extent = {extent.width, extent.height, 1},
        .mipLevels = m_mipLevels,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };

    // Render targets get their own memory, sampled textures are suballocated
    const bool isAttachment = (usage & (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                                        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)) != 0;
    if (!createImage(createInfo, isAttachment)) {
        return false;
    }

    const VkImageAspectFlags aspectMask = VulkanUtility::isDepthFormat(format)
                                              ? VK_IMAGE_ASPECT_DEPTH_BIT
                                              : VK_IMAGE_ASPECT_COLOR_BIT;
    m_subresourceRange = {
        .aspectMask = aspectMask,
        .baseMipLevel = 0, .levelCount = mipLevels,
        .baseArrayLayer = 0, .layerCount = 1,
    };

    // Create image view
    VkImageViewCreateInfo viewCreateInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = m_image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = createInfo.format,
        .subresourceRange = m_subresourceRange,
    };
    if (vkCreateImageView(m_device, &viewCreateInfo, nullptr, &m_imageView) != VK_SUCCESS) {
        return false;
    }

    return true;
}

VkDescriptorImageInfo Texture2D::getDescriptorInfo(VkSampler sampler) const
{
    return VkDescriptorImageInfo{
        .sampler = sampler,
        .imageView = m_imageView,
        .imageLayout = m_layout,
    };
}

template class ImageResource<DepthBuffer>;
template class ImageResource<Texture2D>;

} // namespace ocf::rhi
