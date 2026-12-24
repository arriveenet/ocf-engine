// SPDX-License-Identifier: MIT
#include "ocf/rhi/vulkan/resource/ResourceUploader.h"

#include "ocf/rhi/vulkan/VulkanCommandBuffer.h"

#include "ocf/core/Logger.h"

#include <string.h>

namespace ocf::rhi {

bool ResourceUploader::initialize(VulkanDevice& device)
{
    m_vulkanDevice = &device;

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    auto result = vkCreateFence(m_vulkanDevice->getDevice(), &fenceInfo, nullptr, &m_transferFence);
    return result == VK_SUCCESS;
}

void ResourceUploader::cleanup()
{
    // Transfers never submitted are dropped with the references to their destinations
    m_transferEntries.clear();
    m_transferImageEntries.clear();
    m_owners.releaseAll(*m_vulkanDevice);

    vkDestroyFence(m_vulkanDevice->getDevice(), m_transferFence, nullptr);
    m_transferFence = VK_NULL_HANDLE;
}

bool ResourceUploader::uploadBuffer(VulkanResource* owner, VulkanBuffer& target,
                                    const void* pData, VkDeviceSize size, VkDeviceSize offset,
                                    VkAccessFlags nextAccessMask)
{
    if (size == 0) {
        return true;
    }
    if (offset > target.getSize() || size > target.getSize() - offset) {
        OCF_LOG_ERROR("Buffer upload out of range (offset {}, size {}, buffer size {})", offset,
                      size, target.getSize());
        return false;
    }

    if (target.isHostVisible()) {
        return target.write(pData, size, offset);
    }

    VulkanBuffer stagingBuffer;
    const VulkanBufferDesc desc{
        .size = size,
        .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        .memoryUsage = VulkanMemoryUsage::Upload,
    };
    if (!stagingBuffer.create(m_vulkanDevice->getAllocator(), desc) ||
        !stagingBuffer.write(pData, size)) {
        return false;
    }

    m_owners.add(owner);
    m_transferEntries.push_back(PendingTransfer{.stagingBuffer = std::move(stagingBuffer),
                                                .destinationBuffer = &target,
                                                .dstOffset = offset,
                                                .size = size,
                                                .dstAccessMask = nextAccessMask});
    return true;
}

bool ResourceUploader::uploadImage(VulkanResource* owner, VulkanImage& target,
                                   TextureUploadRequest& request)
{
    m_owners.add(owner);
    auto& entry = m_transferImageEntries.emplace_back();
    entry.destinationTexture = &target;
    entry.stagingBuffer = std::move(request.staging);
    entry.copyRegions = request.copyRegions;
    entry.dstAccessMask = request.nextAccessFlags;
    entry.dstImageLayout = request.nextLayout;
    entry.dstStageFlags = request.nextStageFlags;

    return true;
}

void ResourceUploader::submitAndWait()
{
    VkDevice device = m_vulkanDevice->getDevice();
    VkQueue queue = m_vulkanDevice->getGraphicsQueue();

    auto commandBuffer = m_vulkanDevice->createCommandBuffer();
    commandBuffer->begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

    for (auto& entry : m_transferEntries) {
        const VkBufferCopy copyRegion{
            .srcOffset = 0,
            .dstOffset = entry.dstOffset,
            .size = entry.size,
        };

        vkCmdCopyBuffer(*commandBuffer, entry.stagingBuffer.getBuffer(),
                        entry.destinationBuffer->getBuffer(), 1, &copyRegion);
    }

    std::vector<VkBufferMemoryBarrier2> barriers;
    for (auto& entry : m_transferEntries) {

        VkBufferMemoryBarrier2 barrier{
            .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
            .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .dstAccessMask = entry.dstAccessMask,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .buffer = entry.destinationBuffer->getBuffer(),
            .offset = entry.dstOffset,
            .size = entry.size,
        };
        barriers.push_back(barrier);
    }

    if (!barriers.empty()) {
        VkDependencyInfo depInfo{
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .bufferMemoryBarrierCount = static_cast<uint32_t>(barriers.size()),
            .pBufferMemoryBarriers = barriers.data()
        };
        vkCmdPipelineBarrier2(*commandBuffer, &depInfo);
    }

    // Save the final resource state
    for (auto& entry : m_transferEntries) {
        entry.destinationBuffer->setAccessFlags(entry.dstAccessMask);
    }

    // Process image
    for (auto& entry : m_transferImageEntries) {
        VulkanImage* dst = entry.destinationTexture;
        auto& src = entry.stagingBuffer;

        VkImageSubresourceRange range{
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = 1,
        };

        VkImageMemoryBarrier2 barrier{
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT,
            .srcAccessMask = VK_ACCESS_2_NONE,
            .dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT,
            .dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
            .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = dst->getImage(),
            .subresourceRange = range,
        };
        VkDependencyInfo dependencyInfo{
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .imageMemoryBarrierCount = 1,
            .pImageMemoryBarriers = &barrier,
        };
        vkCmdPipelineBarrier2(*commandBuffer, &dependencyInfo);

        // Transfer and write the image
        vkCmdCopyBufferToImage(*commandBuffer, src.getBuffer(), dst->getImage(),
                               VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                               uint32_t(entry.copyRegions.size()), entry.copyRegions.data());

        barrier = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT,
            .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
            .dstStageMask = entry.dstStageFlags,
            .dstAccessMask = entry.dstAccessMask,
            .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            .newLayout = entry.dstImageLayout,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = dst->getImage(),
            .subresourceRange = range,
        };
        dependencyInfo.pImageMemoryBarriers = &barrier;
        vkCmdPipelineBarrier2(*commandBuffer, &dependencyInfo);

        dst->setLayout(entry.dstImageLayout);
        dst->setAccessFlags(entry.dstAccessMask);
    }

    commandBuffer->end();
    auto cmd = commandBuffer->getHandle();
    VkSubmitInfo submitInfo{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1,
        .pCommandBuffers = &cmd
    };

    vkResetFences(device, 1, &m_transferFence);
    vkQueueSubmit(queue, 1, &submitInfo, m_transferFence);
    vkWaitForFences(device, 1, &m_transferFence, VK_TRUE, UINT64_MAX);

    m_transferEntries.clear();
    m_transferImageEntries.clear();
    commandBuffer.reset();

    // The copies are done, so the destinations may be destroyed
    m_owners.releaseAll(*m_vulkanDevice);
}

} // namespace ocf::rhi