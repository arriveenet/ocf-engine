// SPDX-License-Identifier: MIT

#pragma once

#include "ocf/rhi/HandleAllocator.h"
#include "ocf/rhi/vulkan/VulkanUtility.h"
#include "ocf/rhi/vulkan/VulkanHandles.h"
#include "ocf/rhi/vulkan/VulkanMemoryAllocator.h"
#include "ocf/rhi/vulkan/resource/SamplerCache.h"

#include "ocf/rhi/Device.h"

#include <vulkan/vulkan.h>

#include <array>
#include <deque>
#include <memory>
#include <vector>

namespace ocf::rhi {

class VulkanCommandBuffer;
class VulkanContext;
class VulkanSwapchain;
class ResourceUploader;
class VulkanImage;

class VulkanDevice : public Device {
    friend class VulkanCommandBuffer;
    friend class ResourceUploader;

public:
    static const uint32_t MAX_FRAMES_IN_FLIGHT = 2;

    VulkanDevice(const DeviceConfig& config, VulkanContext& context);
    ~VulkanDevice() override;

    bool initialize();
    void terminate();

    VertexBufferInfoHandle createVertexBufferInfo(uint8_t attributeCount,
                                                  AttributeArray attributes) override;

    VertexBufferHandle createVertexBuffer(uint32_t bufferSize, BufferUsage usage,
                                          VertexBufferInfoHandle vbih) override;

    IndexBufferHandle createIndexBuffer(ElementType elementType, uint32_t indexCount,
                                        BufferUsage usage) override;

    BufferObjectHandle createBufferObject(BufferType type, uint32_t byteCount) override;

    TextureHandle createTexture(SamplerType target, uint8_t levels, TextureFormat format,
                                uint32_t width, uint32_t height, uint32_t depth,
                                TextureUsage usage = TextureUsage::Default) override;

    ShaderModuleHandle createShaderModule(ShaderStage stage, const void* code, size_t size,
                                          const char* entryPoint = "main") override;

    DescriptorSetLayoutHandle createDescriptorLayoutSet(const DescriptorSetLayout& layout) override;

    DescriptorSetHandle createDescriptorSet(DescriptorSetLayoutHandle dslh) override;

    PipelineHandle createPipeline(const PipelineState& pipeline) override;

    SwapchainHandle createSwapchain(Window* window, uint32_t width, uint32_t height,
                                    bool vsync) override;

    TextureHandle createDepthBuffer(uint32_t width, uint32_t height) override;

    RenderTargetHandle createRenderTarget(uint32_t width, uint32_t height, TargetBufferInfo color,
                                          TargetBufferInfo depth) override;

    RenderTargetHandle createDefaultRenderTarget() override;

    void destroyVertexBufferInfo(VertexBufferInfoHandle handle) override;

    void destroyVertexBuffer(VertexBufferHandle handle) override;

    void destroyIndexBuffer(IndexBufferHandle handle) override;

    void destroyPipeline(PipelineHandle handle) override;

    void destroyRenderTarget(RenderTargetHandle handle) override;

    void destroyBufferObject(BufferObjectHandle handle) override;

    void destroyTexture(TextureHandle handle) override;

    void destroyShaderModule(ShaderModuleHandle handle) override;

    void destroyDescriptorSetLayout(DescriptorSetLayoutHandle handle) override;

    void destroyDescriptorSet(DescriptorSetHandle handle) override;

    void updateBufferData(VertexBufferHandle handle, const void* data, size_t size,
                          size_t offset) override;

    void updateIndexBufferData(IndexBufferHandle handle, const void* data, size_t size,
                               size_t offset) override;

    void updateBufferObject(BufferObjectHandle handle, const void* data, size_t size,
                            size_t offset) override;

    void updateDescriptorSet(DescriptorSetHandle handle, BufferObjectHandle buffer,
                             size_t offset) override;

    void updateDescriptorSetTexture(DescriptorSetHandle handle, TextureHandle texture,
                                    const SamplerParameters& sampler, uint32_t binding) override;

    void updateTextureImage(TextureHandle handle, uint8_t level, uint32_t xoffset, uint32_t yoffset,
                            uint32_t zoffset, uint32_t width, uint32_t height, uint32_t depth,
                            PixelBufferDescriptor&& data) override;

    void generateMipmaps(TextureHandle handle) override;

    std::shared_ptr<CommandBuffer> getCommandBuffer() override;

    uint32_t getCurrentFrameIndex() override  { return m_currentFrameIndex; }

    bool beginFrame() override;

    void endFrame() override;

#if OCF_ENABLE_IMGUI
    std::unique_ptr<ImGuiBackend> createImGuiBackend() override;
#endif

    VkDevice getDevice() const noexcept { return m_device; }

    VmaAllocator getAllocator() const noexcept { return m_allocator; }

    /**
     * Releases a reference taken with VulkanResource::acquire(), or the one of the handle.
     * The resource is destroyed with its last reference.
     */
    void releaseResource(VulkanResource* resource);

    VulkanContext& getContext() const noexcept { return m_context; }

    VkCommandPool getCommandPool() const noexcept { return m_commandPool; }

    VkQueue getGraphicsQueue() const noexcept { return m_graphicsQueue; }

    /** The depth attachment of the default render target, or nullptr before createDepthBuffer() */
    VulkanImage* getDepthBuffer();

    VulkanSwapchain* getSwapchain() const noexcept { return m_swapchain; }

private:
    struct FrameContext {
        std::shared_ptr<VulkanCommandBuffer> commandBuffer;
        VkFence inFlightFence = VK_NULL_HANDLE;
        uint64_t frameNumber = 0; // Frame number of the last submission using this context
    };

    template <typename D, typename... ARGS>
    Handle<D> initHandle(ARGS&&... args)
    {
        return m_handleAllocator.allocateAndConstruct<D>(std::forward<ARGS>(args)...);
    }

    /** initHandle() for a VulkanResource, which records its handle to be destroyed by it */
    template <typename D, typename... ARGS>
    Handle<D> initResource(ARGS&&... args)
    {
        static_assert(std::is_base_of_v<VulkanResource, D>);
        Handle<D> handle = initHandle<D>(std::forward<ARGS>(args)...);
        static_cast<VulkanResource*>(handle_cast<D*>(handle))->m_handleId = handle.getId();
        return handle;
    }

    template <typename D, typename B, typename... ARGS>
    std::enable_if_t<std::is_base_of_v<B, D>, D>* construct(Handle<B> const& handle, ARGS&&... args)
    {
        return m_handleAllocator.destroyAndConstruct<D, B>(handle, std::forward<ARGS>(args)...);
    }

    template <typename B, typename D, typename = std::enable_if_t<std::is_base_of_v<B, D>, D>>
    void destruct(Handle<B>& handle, D const* p) noexcept
    {
        m_handleAllocator.deallocate(handle, p);
    }

    template <typename Dp, typename B>
    std::enable_if_t<std::is_pointer_v<Dp> && std::is_base_of_v<B, std::remove_pointer_t<Dp>>, Dp>
    handle_cast(Handle<B>& handle)
    {
        return m_handleAllocator.handle_cast<Dp, B>(handle);
    }

    template <typename Dp, typename B>
    std::enable_if_t<std::is_pointer_v<Dp> && std::is_base_of_v<B, std::remove_pointer_t<Dp>>, Dp>
    handle_cast(const Handle<B>& handle)
    {
        return m_handleAllocator.handle_cast<Dp, B>(handle);
    }

    /** The VkPipeline of the pipeline for the attachment formats, from the pipeline cache */
    VkPipeline getPipeline(const VulkanPipeline& pipeline, VkFormat colorFormat,
                           VkFormat depthFormat);

    VulkanResult createLogicalDevice();

    VulkanResult createMemoryAllocator();

    VulkanResult createCommandPool();

    VulkanResult createDescriptorPool();

    VkDescriptorSet allocateDescriptorSet(VkDescriptorSetLayout layout);

    void freeDescriptorSet(VkDescriptorSet descriptorSet);

    void setDebugObjectName(void* objectHandle, VkObjectType type, const char* name);

    /** Recreate the swapchain and the depth buffer at the size of the window surface */
    VulkanResult recreateSwapchain();

    /** Switches the drawable swapchain image */
    VulkanResult acquireNextImage();

    /** Execute the command in the current frame context and publish the presentation */
    void submitPresent();

    std::shared_ptr<VulkanCommandBuffer> createCommandBuffer();

    void createFrameContexts();

    void destroyFrameContexts();

    FrameContext* getCurrentFrameContext();

    void advanceFrame();

    void buildFeatures();

    /** Creates the depth attachment of the default render target in place */
    bool initDepthImage(VulkanImage& image, VkExtent2D extent);

    /** Writes the resource used by a binding of a descriptor set, referencing it */
    void setDescriptorBinding(VulkanDescriptorSet& descriptorSet, uint32_t binding,
                              VulkanResource* resource);

    /** Destroys a resource whose last reference was released, according to its type */
    void destroyResource(VulkanResource* resource);

    void destroyVertexBufferNow(VertexBufferHandle handle);

    void destroyIndexBufferNow(IndexBufferHandle handle);

    void destroyBufferObjectNow(BufferObjectHandle handle);

    void destroyTextureNow(TextureHandle handle);

    void destroyDescriptorSetNow(DescriptorSetHandle handle);

    void destroyPipelineNow(PipelineHandle handle);

    void destroyRenderTargetNow(RenderTargetHandle handle);

private:
    VulkanContext& m_context;
    HandleAllocatorVK m_handleAllocator;

    VkDevice m_device = VK_NULL_HANDLE;
    VmaAllocator m_allocator = nullptr;
    VkQueue m_graphicsQueue = VK_NULL_HANDLE;
    VkCommandPool m_commandPool = VK_NULL_HANDLE;
    VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;
    VkPhysicalDeviceProperties m_deviceProperties{};
    VulkanSwapchain* m_swapchain = nullptr;
    Window* m_window = nullptr; // Gives the swapchain size when the surface does not
    std::vector<FrameContext> m_frameContext;
    uint32_t m_currentFrameIndex = 0;
    uint64_t m_currentFrameNumber = 1;   // Frame number currently being recorded
    uint64_t m_completedFrameNumber = 0; // Last frame number known to be completed by the GPU

    std::unique_ptr<ResourceUploader> m_resourceUploader;
    TextureHandle m_depthBufferHandle; // Referenced by the device until terminate()
    std::unique_ptr<SamplerCache> m_samplerCache;
    std::unique_ptr<VulkanPipelineCache> m_pipelineCache;
    uint32_t m_nextObjectId = 1; // Ids of shader modules and pipeline layouts in pipeline keys

    VkPhysicalDeviceFeatures2 m_physicalDeviceFeatures{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    VkPhysicalDeviceVulkan11Features m_vulkan11Features{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES};
    VkPhysicalDeviceVulkan12Features m_vulkan12Features{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    VkPhysicalDeviceVulkan13Features m_vulkan13Features{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    VkPhysicalDeviceShaderAtomicFloatFeaturesEXT m_atomicFloatFeatures{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_ATOMIC_FLOAT_FEATURES_EXT};
};

} // namespace ocf::rhi
