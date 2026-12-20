// SPDX-License-Identifier: MIT

#pragma once

#include "ocf/rhi/CommandBuffer.h"
#include "ocf/rhi/vulkan/VulkanResource.h"

#include <vulkan/vulkan.h>

namespace ocf::rhi {

class VulkanDevice;
class VulkanImage;
struct VulkanRenderTarget;

class VulkanCommandBuffer : public CommandBuffer {
public:
    VulkanCommandBuffer(VulkanDevice& device, VkCommandBuffer commandBuffer);
    ~VulkanCommandBuffer() override;

    void begin() override;

    void begin(VkCommandBufferUsageFlags flags);

    void end() override;

    void reset() override;

    void beginRendering(RenderTargetHandle rth, const RenderingInfo& info) override;

    void endRendering() override;

    void bindPipeline(PipelineHandle ph) override;

    void bindDescriptorSets(PipelineHandle ph, DescriptorSetHandle dsh, uint32_t firstSet,
                            uint32_t descriptorSetCount) override;

    void pushConstants(PipelineHandle ph, ShaderStageFlags stages, uint32_t offset, uint32_t size,
                       const void* data) override;

    void bindVertexBuffers(uint32_t firstBinding, uint32_t bindingCount,
                           VertexBufferHandle vbh) override;

    void bindIndexBuffer(IndexBufferHandle ibh, uint32_t offset) override;

    void draw(uint32_t vertexCount, uint32_t instanceCount, uint32_t firstVertex,
              uint32_t firstInstance) override;

    void drawIndexed(uint32_t indexCount, uint32_t instanceCount, uint32_t firstIndex,
                   uint32_t vertexOffset, uint32_t firstInstance) override;

    /** Moves the current swapchain image between the states of a frame */
    void transitionSwapchainImage(ResourceState oldState, ResourceState newState);

    /** Moves an image between the states of a frame, without tracking its layout */
    void transitionImage(const VulkanImage& image, ResourceState oldState,
                         ResourceState newState);

    /**
     * Releases the resources bound since they were last released. Called once the GPU has
     * executed the command buffer, before it is recorded again.
     */
    void releaseResources();

    VkCommandBuffer getHandle() const noexcept { return m_commandBuffer; }

    operator VkCommandBuffer() noexcept  { return m_commandBuffer; }
    operator VkCommandBuffer() const noexcept { return m_commandBuffer; }

private:
    /** Moves an attachment of an offscreen render target from its tracked layout to newLayout */
    void transitionAttachment(VulkanImage& image, VkImageLayout newLayout,
                              VkPipelineStageFlags2 dstStage, VkAccessFlags2 dstAccess);

    VulkanDevice& m_device;
    VkCommandBuffer m_commandBuffer;

    // The resources the recorded commands use, kept alive until the GPU has executed them
    VulkanResourceList m_resources;
    uint32_t m_renderingCount = 0; // Rendering passes recorded since begin()

    // The rendering pass being recorded. Pipelines are bound for its attachment formats.
    VulkanRenderTarget* m_currentTarget = nullptr;
    VkFormat m_colorFormat = VK_FORMAT_UNDEFINED;
    VkFormat m_depthFormat = VK_FORMAT_UNDEFINED;
};

} // namespace ocf::rhi
