// SPDX-License-Identifier: MIT
#pragma once

#include "ocf/rhi/vulkan/VulkanBuffer.h"
#include "ocf/rhi/vulkan/VulkanDevice.h"

#include <memory>
#include <vector>

namespace ocf::rhi {

struct TextureUploadRequest {
    VulkanBuffer staging; ///< Moved into the uploader, which keeps it until the copy is done
    std::vector<VkBufferImageCopy> copyRegions;

    VkAccessFlags nextAccessFlags;
    VkImageLayout nextLayout;
    VkPipelineStageFlags nextStageFlags;
};

class ResourceUploader {
public:
    ResourceUploader() = default;
    ~ResourceUploader() = default;

    bool initialize(VulkanDevice& device);
    void cleanup();
    
    /**
     * Writes size bytes at offset in the target. Host-visible buffers are written directly;
     * the others are copied through a staging buffer by the next submitAndWait().
     * The target must stay alive until then.
     */
    bool uploadBuffer(VulkanBuffer& target, const void* pData, VkDeviceSize size,
                      VkDeviceSize offset, VkAccessFlags nextAccessMask);

    bool uploadImage(std::shared_ptr<IImageResource> target, TextureUploadRequest& request);

    void submitAndWait();

private:
    struct PendingTransfer {
        VulkanBuffer stagingBuffer;
        VulkanBuffer* destinationBuffer = nullptr;
        VkDeviceSize dstOffset = 0;
        VkDeviceSize size = 0;
        VkAccessFlags dstAccessMask = VK_ACCESS_NONE;
    };

    struct PendingImageTransfer {
        VulkanBuffer stagingBuffer;
        std::shared_ptr<IImageResource> destinationTexture;
        std::vector<VkBufferImageCopy> copyRegions;
        VkAccessFlags dstAccessMask;
        VkImageLayout dstImageLayout;
        VkPipelineStageFlags dstStageFlags;
    };

    VulkanDevice* m_vulkanDevice = nullptr;
    VkFence m_transferFence = VK_NULL_HANDLE;
    std::vector<PendingTransfer> m_transferEntries;
    std::vector<PendingImageTransfer> m_transferImageEntries;
};


} // namespace ocf::rhi
