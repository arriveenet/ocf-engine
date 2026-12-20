// SPDX-License-Identifier: MIT

#include "ocf/rhi/vulkan/VulkanDevice.h"

#include "ocf/rhi/vulkan/VulkanHandles.h"
#include "ocf/rhi/vulkan/VulkanUtility.h"
#include "ocf/rhi/vulkan/resource/ResourceUploader.h"
#include "ocf/rhi/vulkan/VulkanImage.h"
#include "ocf/rhi/vulkan/VulkanBuffer.h"
#include "ocf/rhi/vulkan/VulkanCommandBuffer.h"
#include "ocf/rhi/vulkan/VulkanContext.h"
#include "ocf/rhi/vulkan/VulkanImGuiBackend.h"
#include "ocf/rhi/vulkan/VulkanPipelineBuilder.h"
#include "ocf/rhi/vulkan/VulkanSwapchain.h"

#include "ocf/core/Logger.h"
#include "ocf/platform/Window.h"

#include <algorithm>
#include <cstring>
#include <thread>
#include <vk_mem_alloc.h>
#include <vulkan/vulkan_core.h>

namespace {

template <typename T>
void buildExtensionChain(T& last)
{
    last.pNext = nullptr;
}

template <typename T, typename U, typename... Rest>
void buildExtensionChain(T& current, U& next, Rest&... rest)
{
    current.pNext = &next;
    buildExtensionChain(next, rest...);
}

} // namespace

namespace ocf {
namespace rhi {

VulkanDevice::VulkanDevice(const DeviceConfig& config, VulkanContext& context)
    : m_context(context)
    , m_handleAllocator("Handles", config.handlePoolSize)
{
}

VulkanDevice::~VulkanDevice()
{
    terminate();
}

bool VulkanDevice::initialize()
{
    // Create logical device and queues
    VulkanResult result = createLogicalDevice();
    if (!result) {
        VulkanUtility::logError(result.unwrapErr());
        return false;
    }

    // Create memory allocator
    result = createMemoryAllocator();
    if (!result) {
        VulkanUtility::logError(result.unwrapErr());
        return false;
    }

    // Create command pool
    result = createCommandPool();
    if (!result) {
        VulkanUtility::logError(result.unwrapErr());
        return false;
    }

    // Create descriptor pool
    result = createDescriptorPool();
    if (!result) {
        VulkanUtility::logError(result.unwrapErr());
        return false;
    }

    // Get device properties
    VkPhysicalDevice physicalDevice = m_context.getPhysicalDevice();
    vkGetPhysicalDeviceProperties(physicalDevice, &m_deviceProperties);

    // Initialize Resource Uploader
    m_resourceUploader = std::make_unique<ResourceUploader>();
    m_resourceUploader->initialize(*this);

    // Create sampler cache
    m_samplerCache =
        std::make_unique<SamplerCache>(m_device, m_deviceProperties.limits.maxSamplerAnisotropy);

    m_pipelineCache = std::make_unique<VulkanPipelineCache>(m_device);

    OCF_LOG_INFO("Selected GPU: {} (type: {})", m_deviceProperties.deviceName,
                 VulkanUtility::getPhysicalDeviceTypeString(m_deviceProperties.deviceType));
    return true;
}

void VulkanDevice::terminate()
{
    // Wait for the device to be idle before destroying resources
    vkDeviceWaitIdle(m_device);

    // The GPU is idle, so the command buffers and the pending uploads no longer need their
    // resources. Resources destroyed by the application go with their last reference.
    for (auto& frame : m_frameContext) {
        frame.commandBuffer->releaseResources();
    }

    if (m_resourceUploader) {
        m_resourceUploader->cleanup();
        m_resourceUploader.reset();
    }

    if (m_depthBufferHandle) {
        releaseResource(handle_cast<VulkanTexture*>(m_depthBufferHandle));
        m_depthBufferHandle.clear();
    }

    if (m_samplerCache) {
        m_samplerCache.reset();
    }

    if (m_pipelineCache) {
        m_pipelineCache.reset();
    }

    destroyFrameContexts();

    if (m_swapchain != nullptr) {
        m_swapchain->destroy();
        m_swapchain->~VulkanSwapchain();
        m_swapchain = nullptr;
    }

    vkDestroyDescriptorPool(m_device, m_descriptorPool, nullptr);

    vkDestroyCommandPool(m_device, m_commandPool, nullptr);
    m_commandPool = VK_NULL_HANDLE;

    // Every allocation must be freed by now: VMA asserts on leaked allocations
    if (m_allocator != nullptr) {
        vmaDestroyAllocator(m_allocator);
        m_allocator = nullptr;
    }

    vkDestroyDevice(m_device, nullptr);
    m_device = VK_NULL_HANDLE;

    m_context.terminate();
}

VertexBufferInfoHandle VulkanDevice::createVertexBufferInfo(uint8_t attributeCount,
                                                            AttributeArray attributes)
{
    Handle<VulkanVertexBufferInfo> handle = initHandle<VulkanVertexBufferInfo>();
    construct<VulkanVertexBufferInfo>(handle, attributeCount, attributes);
    return VertexBufferInfoHandle{handle.getId()};
}

VertexBufferHandle VulkanDevice::createVertexBuffer(uint32_t bufferSize, BufferUsage usage,
                                                    VertexBufferInfoHandle vbih)
{
    Handle<VulkanVertexBuffer> handle = initResource<VulkanVertexBuffer>(vbih);
    VulkanVertexBuffer* vb = handle_cast<VulkanVertexBuffer*>(handle);

    const VulkanBufferDesc desc{
        .size = bufferSize,
        .usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        .memoryUsage = VulkanMemoryUsage::GpuOnly,
    };
    if (!vb->buffer.create(m_allocator, desc)) {
        OCF_LOG_ERROR("Failed to create vertex buffer");
        destruct(handle, vb);
        return Handle<VertexBufferHandle>{};
    }
    vb->buffer.setAccessFlags(VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT);

    return Handle<VertexBufferHandle>{handle.getId()};
}

IndexBufferHandle VulkanDevice::createIndexBuffer(ElementType elementType, uint32_t indexCount,
                                                  BufferUsage usage)
{
    Handle<VulkanIndexBuffer> handle = initResource<VulkanIndexBuffer>();
    VulkanIndexBuffer* ib = handle_cast<VulkanIndexBuffer*>(handle);

    const uint8_t elementSize = static_cast<uint8_t>(getElementTypeSize(elementType));
    const VkDeviceSize size = elementSize * static_cast<VkDeviceSize>(indexCount);

    ib->count = indexCount;
    ib->elementSize = elementSize;

    const VulkanBufferDesc desc{
        .size = size,
        .usage = VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        .memoryUsage = VulkanMemoryUsage::GpuOnly,
    };
    if (!ib->buffer.create(m_allocator, desc)) {
        OCF_LOG_ERROR("Failed to create index buffer");
        destruct(handle, ib);
        return Handle<IndexBufferHandle>{};
    }
    ib->buffer.setAccessFlags(VK_ACCESS_INDEX_READ_BIT);

    return Handle<IndexBufferHandle>{handle.getId()};
}

BufferObjectHandle VulkanDevice::createBufferObject(BufferType type, uint32_t byteCount)
{
    Handle<VulkanBufferObject> handle = initResource<VulkanBufferObject>();
    VulkanBufferObject* bo = handle_cast<VulkanBufferObject*>(handle);

    if (type == BufferType::Uniform) {
        // Written by the CPU every frame and read by the shaders
        const VulkanBufferDesc desc{
            .size = byteCount,
            .usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
            .memoryUsage = VulkanMemoryUsage::Upload,
        };
        if (!bo->buffer.create(m_allocator, desc)) {
            OCF_LOG_ERROR("Failed to create uniform buffer");
            destruct(handle, bo);
            return Handle<BufferObjectHandle>{};
        }
        bo->buffer.setAccessFlags(VK_ACCESS_UNIFORM_READ_BIT);
    }

    return Handle<BufferObjectHandle>{handle.getId()};
}

TextureHandle VulkanDevice::createTexture(SamplerType target, uint8_t levels, TextureFormat format,
                                          uint32_t width, uint32_t height, uint32_t depth,
                                          TextureUsage usage)
{
    Handle<VulkanTexture> handle = initResource<VulkanTexture>();
    VulkanTexture* tex = handle_cast<VulkanTexture*>(handle);

    VkExtent2D extent{
        .width = uint32_t(width),
        .height = uint32_t(height)
    };

    const VkFormat vkFormat = VulkanUtility::getTextureFormat(format);
    const uint32_t mipLevels = levels;

    // Set the destination texture
    const VulkanImageDesc desc{
        .extent = extent,
        .format = vkFormat,
        .mipLevels = mipLevels,
        .usage = VulkanUtility::getImageUsageFlags(usage),
    };
    if (!tex->image.init(m_device, m_allocator, desc)) {
        OCF_LOG_ERROR("Failed to create texture ({}x{})", width, height);
    }
    tex->width = static_cast<uint16_t>(width);
    tex->height = static_cast<uint16_t>(height);
    tex->usage = usage;

    return Handle<TextureHandle>{handle.getId()};
}

ShaderModuleHandle VulkanDevice::createShaderModule(ShaderStage stage, const void* code,
                                                    size_t size, const char* entryPoint)
{
    // SPIR-V is a stream of 32-bit words
    if (code == nullptr || size == 0 || size % sizeof(uint32_t) != 0) {
        OCF_LOG_ERROR("Invalid SPIR-V code of {} bytes", size);
        return {};
    }

    Handle<VulkanShaderModule> handle = initHandle<VulkanShaderModule>();

    VulkanShaderModule* shader = construct<VulkanShaderModule>(handle);

    shader->stage = stage;
    shader->entryPoint = entryPoint;

    // Copied, as pCode must be aligned to 4 bytes, which the caller's buffer may not be
    std::vector<uint32_t> words(size / sizeof(uint32_t));
    std::memcpy(words.data(), code, size);

    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = size;
    createInfo.pCode = words.data();

    VkShaderModule module = VK_NULL_HANDLE;
    VkResult result = vkCreateShaderModule(m_device, &createInfo, nullptr, &module);
    VK_CHECK_RESULT(result);
    shader->module =
        std::make_shared<VulkanShaderModuleObject>(m_device, module, m_nextObjectId++);
 
    return Handle<RHIShaderModule>{handle.getId()};
}

DescriptorSetLayoutHandle VulkanDevice::createDescriptorLayoutSet(const DescriptorSetLayout& layout)
{
    Handle<VulkanDescriptorSetLayout> handle = initHandle<VulkanDescriptorSetLayout>();
    VulkanDescriptorSetLayout* dsl = construct<VulkanDescriptorSetLayout>(handle);

    dsl->layout = layout;

    std::vector<VkDescriptorSetLayoutBinding> bindings;
    for (const auto& descriptor : layout.descriptors) {
        VkDescriptorSetLayoutBinding binding
        {
            .binding = descriptor.binding,
            .descriptorType = VulkanUtility::getDescriptorType(descriptor.type),
            .descriptorCount = 1,
            .stageFlags = VulkanUtility::getShaderStageFlagBits(descriptor.shaderStageFlags),
            .pImmutableSamplers = nullptr,
        };
        bindings.push_back(binding);
    }

    VkDescriptorSetLayoutCreateInfo layoutInfo{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .bindingCount = uint32_t(bindings.size()),
        .pBindings = bindings.data(),
    };

    VkResult result = vkCreateDescriptorSetLayout(m_device, &layoutInfo, nullptr, &dsl->vk.id);
    VK_CHECK_RESULT(result);

    return Handle<RHIDescriptorSetLayout>{handle.getId()};
}

DescriptorSetHandle VulkanDevice::createDescriptorSet(DescriptorSetLayoutHandle dslh)
{
    Handle<VulkanDescriptorSet> handle = initResource<VulkanDescriptorSet>();
    VulkanDescriptorSet* ds = handle_cast<VulkanDescriptorSet*>(handle);

    VulkanDescriptorSetLayout* dsl = handle_cast<VulkanDescriptorSetLayout*>(dslh);

    ds->vk.id = allocateDescriptorSet(dsl->vk.id);


    return Handle<RHIDescriptorSet>{handle.getId()};
}

PipelineHandle VulkanDevice::createPipeline(const PipelineState& state)
{
    Handle<VulkanPipeline> handle = initResource<VulkanPipeline>();
    VulkanPipeline* pipeline = handle_cast<VulkanPipeline*>(handle);

    VkDescriptorSetLayout setLayouts[DESCRIPTOR_SET_COUNT_MAX] = {};
    uint32_t setLayoutCount = 0;
    for (auto& layout : state.pipelineLayout.setLayout) {
        if (layout.getId() != HandleBase::nullid) {
            VulkanDescriptorSetLayout* dsl = handle_cast<VulkanDescriptorSetLayout*>(layout);
            setLayouts[setLayoutCount++] = dsl->vk.id;
        }
    }

    const PushConstantRange& pushConstant = state.pipelineLayout.pushConstant;
    VkPushConstantRange pushConstantRange{
        .stageFlags = VulkanUtility::getShaderStageFlagBits(pushConstant.stages),
        .offset = 0,
        .size = pushConstant.size,
    };

    // Create pipeline layout
    VkPipelineLayoutCreateInfo layoutInfo{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = setLayoutCount,
        .pSetLayouts = setLayouts,
        .pushConstantRangeCount = pushConstant.size > 0 ? 1u : 0u,
        .pPushConstantRanges = pushConstant.size > 0 ? &pushConstantRange : nullptr,
    };
    VkPipelineLayout pipelineLayout;
    auto result = vkCreatePipelineLayout(m_device, &layoutInfo, nullptr, &pipelineLayout);
    if (result != VK_SUCCESS) {
        OCF_LOG_ERROR("Failed to create pipeline layout");

    }
    pipeline->vk.layout = pipelineLayout;

    // The VkPipeline depends on the render target it is drawn into, so it is built when bound.
    // The description keeps the shader modules alive until then.
    pipeline->description = std::make_unique<VulkanPipeline::Description>();
    VulkanPipeline::Description& description = *pipeline->description;

    VulkanShaderModule* vs = handle_cast<VulkanShaderModule*>(state.vertexShader);
    VulkanShaderModule* fs = handle_cast<VulkanShaderModule*>(state.fragmentShader);
    description.vertexShader = vs->module;
    description.vertexEntryPoint = vs->entryPoint;
    description.fragmentShader = fs->module;
    description.fragmentEntryPoint = fs->entryPoint;

    // Everything in the key but the attachment formats, which are set when bound
    VulkanPipelineCache::PipelineKey& key = description.key;
    key.vertexShader = vs->module->getId();
    key.fragmentShader = fs->module->getId();
    key.layout = m_nextObjectId++;
    key.rasterState = state.rasterState.value;
    key.topology = VulkanUtility::getPrimitiveTopology(state.primitiveType);

    VulkanVertexBufferInfo* vbi = handle_cast<VulkanVertexBufferInfo*>(state.vertexBufferInfo);
    for (size_t i = 0, n = vbi->attributes.size(); i < n; i++) {
        const auto& attribute = vbi->attributes[i];
        const uint8_t buffer = attribute.buffer;
        if (buffer != Attribute::BUFFER_UNUSED) {
            key.attributes[key.attributeCount++] = VulkanPipelineCache::VertexAttribute{
                .location = uint32_t(i),
                .format = VulkanUtility::getElementType(attribute.type),
                .offset = attribute.offset,
            };

            key.vertexStride = attribute.stride;
        }
    }

    return Handle<RHIPipeline>{handle.getId()};
}

VkPipeline VulkanDevice::getPipeline(const VulkanPipeline& pipeline, VkFormat colorFormat,
                                     VkFormat depthFormat)
{
    const VulkanPipeline::Description& description = *pipeline.description;

    VulkanPipelineCache::PipelineKey key = description.key;
    key.colorFormat = colorFormat;
    key.depthFormat = depthFormat;

    const VulkanPipelineCache::PipelineObjects objects{
        .vertexShader = description.vertexShader->get(),
        .vertexEntryPoint = description.vertexEntryPoint,
        .fragmentShader = description.fragmentShader->get(),
        .fragmentEntryPoint = description.fragmentEntryPoint,
        .layout = pipeline.vk.layout,
    };
    return m_pipelineCache->getPipeline(key, objects, m_currentFrameNumber);
}

SwapchainHandle VulkanDevice::createSwapchain(Window* window, uint32_t width, uint32_t height,
                                              bool vsync)
{
    Handle<VulkanSwapchain> handle = initHandle<VulkanSwapchain>(*this);
    VulkanSwapchain* swapchain = handle_cast<VulkanSwapchain*>(handle);

    if (m_swapchain == nullptr) {
        m_swapchain = swapchain;
        m_window = window;
    }

    if (m_context.getSurface() == VK_NULL_HANDLE) {
        VulkanResult result = m_context.createSurface(window);
        if (!result) {
            return Handle<RHISwapchain>();
        }
    }

    swapchain->create(width, height, vsync);

    destroyFrameContexts();
    createFrameContexts();

    return Handle<RHISwapchain>{handle.getId()};
}

bool VulkanDevice::initDepthImage(VulkanImage& image, VkExtent2D extent)
{
    const VulkanImageDesc desc{
        .extent = extent,
        .format = VK_FORMAT_D32_SFLOAT,
        .mipLevels = 1,
        .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
    };
    if (!image.init(m_device, m_allocator, desc)) {
        OCF_LOG_ERROR("Failed to create depth buffer ({}x{})", extent.width, extent.height);
        return false;
    }
    return true;
}

VulkanImage* VulkanDevice::getDepthBuffer()
{
    if (!m_depthBufferHandle) {
        return nullptr;
    }
    VulkanImage& image = handle_cast<VulkanTexture*>(m_depthBufferHandle)->image;
    return image.isValid() ? &image : nullptr;
}

TextureHandle VulkanDevice::createDepthBuffer(uint32_t width, uint32_t height)
{
    Handle<VulkanTexture> handle = initResource<VulkanTexture>();
    VulkanTexture* tex = handle_cast<VulkanTexture*>(handle);

    VkExtent2D extent{
        .width = width,
        .height = height,
    };

    initDepthImage(tex->image, extent);

    // The device keeps its own reference, as it recreates the image with the swapchain
    if (m_depthBufferHandle) {
        releaseResource(handle_cast<VulkanTexture*>(m_depthBufferHandle));
    }
    tex->acquire();
    m_depthBufferHandle = Handle<RHITexture>{handle.getId()};

    return Handle<RHITexture>{handle.getId()};
}

RenderTargetHandle VulkanDevice::createRenderTarget(uint32_t width, uint32_t height,
                                                    TargetBufferInfo color, TargetBufferInfo depth)
{
    assert(color.level == 0 && depth.level == 0 && "Only mipmap level 0 can be rendered to");

    Handle<VulkanRenderTarget> handle = initResource<VulkanRenderTarget>(width, height);
    VulkanRenderTarget* rt = handle_cast<VulkanRenderTarget*>(handle);

    // The render target references the textures, so it stays valid if they are destroyed first
    if (color.handle) {
        VulkanTexture* tex = handle_cast<VulkanTexture*>(color.handle);
        assert((tex->usage & TextureUsage::ColorAttachment) && "Texture is not a color attachment");
        tex->acquire();
        rt->color = tex;
        rt->colorSampleable = tex->usage & TextureUsage::Sampleable;
    }
    if (depth.handle) {
        VulkanTexture* tex = handle_cast<VulkanTexture*>(depth.handle);
        assert((tex->usage & TextureUsage::DepthAttachment) && "Texture is not a depth attachment");
        tex->acquire();
        rt->depth = tex;
        rt->depthSampleable = tex->usage & TextureUsage::Sampleable;
    }

    return Handle<RHIRenderTarget>{handle.getId()};
}

RenderTargetHandle VulkanDevice::createDefaultRenderTarget()
{
    const VkExtent2D extent = m_swapchain->getExtent();

    Handle<VulkanRenderTarget> handle =
        initResource<VulkanRenderTarget>(extent.width, extent.height);
    VulkanRenderTarget* rt = handle_cast<VulkanRenderTarget*>(handle);
    rt->isDefault = true;

    return Handle<RHIRenderTarget>{handle.getId()};
}

void VulkanDevice::destroyVertexBufferInfo(VertexBufferInfoHandle handle)
{
    if (handle) {
        VulkanVertexBufferInfo* vbi = handle_cast<VulkanVertexBufferInfo*>(handle);
        destruct(handle, vbi);
    }
}

void VulkanDevice::destroyVertexBuffer(VertexBufferHandle handle)
{
    // Destroyed now, or when the last command buffer, descriptor set or render target using it
    // releases it
    if (handle) {
        releaseResource(handle_cast<VulkanVertexBuffer*>(handle));
    }
}

void VulkanDevice::destroyVertexBufferNow(VertexBufferHandle handle)
{
    if (handle) {
        VulkanVertexBuffer* vb = handle_cast<VulkanVertexBuffer*>(handle);
        destruct(handle, vb);
    }
}

void VulkanDevice::destroyIndexBuffer(IndexBufferHandle handle)
{
    // Destroyed now, or when the last command buffer, descriptor set or render target using it
    // releases it
    if (handle) {
        releaseResource(handle_cast<VulkanIndexBuffer*>(handle));
    }
}

void VulkanDevice::destroyIndexBufferNow(IndexBufferHandle handle)
{
    if (handle) {
        VulkanIndexBuffer* ib = handle_cast<VulkanIndexBuffer*>(handle);
        destruct(handle, ib);
    }
}

void VulkanDevice::destroyBufferObject(BufferObjectHandle handle)
{
    // Destroyed now, or when the last command buffer, descriptor set or render target using it
    // releases it
    if (handle) {
        releaseResource(handle_cast<VulkanBufferObject*>(handle));
    }
}

void VulkanDevice::destroyBufferObjectNow(BufferObjectHandle handle)
{
    if (!handle) {
        return;
    }

    VulkanBufferObject* bo = handle_cast<VulkanBufferObject*>(handle);
    destruct(handle, bo);
}

void VulkanDevice::destroyTexture(TextureHandle handle)
{
    // Destroyed now, or when the last command buffer, descriptor set or render target using it
    // releases it
    if (handle) {
        releaseResource(handle_cast<VulkanTexture*>(handle));
    }
}

void VulkanDevice::destroyTextureNow(TextureHandle handle)
{
    if (!handle) {
        return;
    }

    VulkanTexture* tex = handle_cast<VulkanTexture*>(handle);
    destruct(handle, tex);
}

void VulkanDevice::destroyShaderModule(ShaderModuleHandle handle)
{
    if (!handle) {
        return;
    }

    // The VkShaderModule lives on while pipelines built from it still need it
    VulkanShaderModule* shaderModule = handle_cast<VulkanShaderModule*>(handle);
    destruct(handle, shaderModule);
}

void VulkanDevice::destroyDescriptorSetLayout(DescriptorSetLayoutHandle handle)
{
    if (!handle) {
        return;
    }

    VulkanDescriptorSetLayout* dsl = handle_cast<VulkanDescriptorSetLayout*>(handle);
    vkDestroyDescriptorSetLayout(m_device, dsl->vk.id, nullptr);

    destruct(handle, dsl);
}

void VulkanDevice::destroyDescriptorSet(DescriptorSetHandle handle)
{
    // Destroyed now, or when the last command buffer, descriptor set or render target using it
    // releases it
    if (handle) {
        releaseResource(handle_cast<VulkanDescriptorSet*>(handle));
    }
}

void VulkanDevice::destroyDescriptorSetNow(DescriptorSetHandle handle)
{
    if (!handle) {
        return;
    }

    VulkanDescriptorSet* ds = handle_cast<VulkanDescriptorSet*>(handle);
    freeDescriptorSet(ds->vk.id);

    for (auto& [binding, resource] : ds->bindings) {
        releaseResource(resource);
    }
    ds->bindings.clear();

    destruct(handle, ds);
}

void VulkanDevice::destroyPipeline(PipelineHandle handle)
{
    // Destroyed now, or when the last command buffer, descriptor set or render target using it
    // releases it
    if (handle) {
        releaseResource(handle_cast<VulkanPipeline*>(handle));
    }
}

void VulkanDevice::destroyPipelineNow(PipelineHandle handle)
{
    if (!handle) {
        return;
    }

    VulkanPipeline* pipeline = handle_cast<VulkanPipeline*>(handle);
    if (pipeline == nullptr) {
        return;
    }

    // The VkPipelines built from it stay in the pipeline cache until they age out. They can never
    // be looked up again, as the ids in their keys are not reused.
    if (pipeline->vk.layout != VK_NULL_HANDLE) {
        vkDestroyPipelineLayout(m_device, pipeline->vk.layout, nullptr);
        pipeline->vk.layout = VK_NULL_HANDLE;
    }

    destruct(handle, pipeline);
}

void VulkanDevice::destroyRenderTarget(RenderTargetHandle handle)
{
    // Destroyed now, or when the last command buffer, descriptor set or render target using it
    // releases it
    if (handle) {
        releaseResource(handle_cast<VulkanRenderTarget*>(handle));
    }
}

void VulkanDevice::destroyRenderTargetNow(RenderTargetHandle handle)
{
    if (!handle) {
        return;
    }

    VulkanRenderTarget* rt = handle_cast<VulkanRenderTarget*>(handle);
    if (rt->color != nullptr) {
        releaseResource(rt->color);
    }
    if (rt->depth != nullptr) {
        releaseResource(rt->depth);
    }
    destruct(handle, rt);
}

void VulkanDevice::updateBufferData(VertexBufferHandle handle, const void* data, size_t size,
                                    size_t offset)
{
    if (!handle) {
        return;
    }

    VulkanVertexBuffer* vb = handle_cast<VulkanVertexBuffer*>(handle);
    if (!m_resourceUploader->uploadBuffer(vb, vb->buffer, data, size, offset,
                                          VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT)) {
        OCF_LOG_ERROR("Failed to update vertex buffer");
    }
}

void VulkanDevice::updateIndexBufferData(IndexBufferHandle handle, const void* data, size_t size,
                                         size_t offset)
{
    if (!handle) {
        return;
    }

    VulkanIndexBuffer* ib = handle_cast<VulkanIndexBuffer*>(handle);
    if (!m_resourceUploader->uploadBuffer(ib, ib->buffer, data, size, offset,
                                          VK_ACCESS_INDEX_READ_BIT)) {
        OCF_LOG_ERROR("Failed to update index buffer");
    }
}

void VulkanDevice::updateBufferObject(BufferObjectHandle handle, const void* data, size_t size,
                                      size_t offset)
{
    if(!handle){
        return;
    }

    VulkanBufferObject* bufferObject = handle_cast<VulkanBufferObject*>(handle);
    if (!bufferObject->buffer.write(data, size, offset)) {
        OCF_LOG_ERROR("Failed to update buffer object");
    }
}

void VulkanDevice::updateDescriptorSet(DescriptorSetHandle handle, BufferObjectHandle buffer,
                                       size_t offset)
{
    if (!handle || !buffer) {
        return;
    }

    VulkanDescriptorSet* descriptorSet = handle_cast<VulkanDescriptorSet*>(handle);
    VulkanBufferObject* bufferObject = handle_cast<VulkanBufferObject*>(buffer);

    VkDescriptorBufferInfo bufferInfo{
        .buffer = bufferObject->buffer.getBuffer(),
        .offset = 0,
        .range = bufferObject->buffer.getSize(),
    };

    std::vector<VkWriteDescriptorSet> writes{
        {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = descriptorSet->vk.id,
            .dstBinding = 0,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .pBufferInfo = &bufferInfo,
        },
    };

    vkUpdateDescriptorSets(m_device, uint32_t(writes.size()), writes.data(), 0, nullptr);
    setDescriptorBinding(*descriptorSet, 0, bufferObject);
}

void VulkanDevice::updateDescriptorSetTexture(DescriptorSetHandle handle, TextureHandle texture,
                                              const SamplerParameters& sampler, uint32_t binding)
{
    if (!handle || !texture) {
        return;
    }

    VulkanDescriptorSet* descriptorSet = handle_cast<VulkanDescriptorSet*>(handle);
    VulkanTexture* vkTexture = handle_cast<VulkanTexture*>(texture);

    VkDescriptorImageInfo imageInfo{
        .sampler = m_samplerCache->getSampler(sampler),
        .imageView = vkTexture->image.getImageView(),
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };

    std::vector<VkWriteDescriptorSet> writes{
        {
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet = descriptorSet->vk.id,
            .dstBinding = binding,
            .dstArrayElement = 0,
            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .pImageInfo = &imageInfo
        },
    };

    vkUpdateDescriptorSets(m_device, uint32_t(writes.size()), writes.data(), 0, nullptr);
    setDescriptorBinding(*descriptorSet, binding, vkTexture);
}

void VulkanDevice::updateTextureImage(TextureHandle handle, uint8_t level, uint32_t xoffset,
                                      uint32_t yoffset, uint32_t zoffset, uint32_t width,
                                      uint32_t height, uint32_t depth, PixelBufferDescriptor&& data)
{
    if (!handle) {
        return;
    }

    VulkanTexture* tex = handle_cast<VulkanTexture*>(handle);

    VkExtent3D extent{
        .width = width,
        .height = height,
        .depth = depth,
    };

    VkOffset3D offset{
        .x = static_cast<int32_t>(xoffset),
        .y = static_cast<int32_t>(yoffset),
        .z = static_cast<int32_t>(zoffset),
    };

    // Create staging buffer
    VulkanBuffer staging;
    const VulkanBufferDesc stagingDesc{
        .size = data.size,
        .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        .memoryUsage = VulkanMemoryUsage::Upload,
    };
    const bool staged = staging.create(m_allocator, stagingDesc) &&
                        staging.write(data.getBuffer(), data.size);

    // Call PixelBuffer callback: the pixels have been copied, or are dropped on failure
    if (data.hasCallback()) {
        auto callback = data.getCallback();
        callback(data.buffer, data.size, data.getUser());
    }

    if (!staged) {
        OCF_LOG_ERROR("Failed to create staging buffer for texture");
        return;
    }

    // Set transfer region
    VkBufferImageCopy region{
        .bufferOffset = 0,
        .bufferRowLength = 0,
        .bufferImageHeight = 0,
        .imageSubresource =
            {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .mipLevel = 0,
                .baseArrayLayer = 0,
                .layerCount = 1,
            },
        .imageOffset = offset,
        .imageExtent = extent
    };

    TextureUploadRequest request{.staging = std::move(staging),
                                 .copyRegions = {region},
                                 .nextAccessFlags = VK_ACCESS_SHADER_READ_BIT,
                                 .nextLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                 .nextStageFlags = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT};

    m_resourceUploader->uploadImage(tex, tex->image, request);
}

void VulkanDevice::generateMipmaps(TextureHandle handle)
{
    if (!handle) {
        return;
    }

    VulkanTexture* tex = handle_cast<VulkanTexture*>(handle);
    if (!tex || !tex->image.isValid()) {
        return;
    }

    const uint32_t mipLevels = tex->image.getMipmapCount();
    if (mipLevels <= 1) {
        return;
    }

    m_resourceUploader->submitAndWait();

    auto commandBuffer = createCommandBuffer();
    commandBuffer->begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

    VkImage image = tex->image.getImage();
    VkExtent2D extent = tex->image.getExtent();

    VulkanUtility::transitionImageLayout(
        *commandBuffer,
        image,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
        VK_ACCESS_2_SHADER_READ_BIT,
        VK_PIPELINE_STAGE_2_TRANSFER_BIT,
        VK_ACCESS_2_TRANSFER_READ_BIT,
        0,
        1);

    uint32_t mipWidth = extent.width;
    uint32_t mipHeight = extent.height;

    for (uint32_t i = 1; i < mipLevels; i++) {
        VulkanUtility::transitionImageLayout(
            *commandBuffer,
            image,
            VK_IMAGE_LAYOUT_UNDEFINED,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT,
            VK_ACCESS_2_NONE,
            VK_PIPELINE_STAGE_2_TRANSFER_BIT,
            VK_ACCESS_2_TRANSFER_WRITE_BIT,
            i,
            1);

        VkImageBlit blit{
            .srcSubresource = {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .mipLevel = i - 1,
                .baseArrayLayer = 0,
                .layerCount = 1,
            },
            .srcOffsets = {
                {0, 0, 0},
                {static_cast<int32_t>(mipWidth), static_cast<int32_t>(mipHeight), 1}
            },
            .dstSubresource = {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .mipLevel = i,
                .baseArrayLayer = 0,
                .layerCount = 1,
            },
            .dstOffsets = {
                {0, 0, 0},
                {static_cast<int32_t>(mipWidth > 1 ? mipWidth / 2 : 1),
                 static_cast<int32_t>(mipHeight > 1 ? mipHeight / 2 : 1), 1}
            },
        };

        vkCmdBlitImage(*commandBuffer,
                       image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                       image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                       1, &blit,
                       VK_FILTER_LINEAR);

        VulkanUtility::transitionImageLayout(
            *commandBuffer,
            image,
            VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_PIPELINE_STAGE_2_TRANSFER_BIT,
            VK_ACCESS_2_TRANSFER_READ_BIT,
            VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
            VK_ACCESS_2_SHADER_READ_BIT,
            i - 1,
            1);

        VulkanUtility::transitionImageLayout(
            *commandBuffer,
            image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            VK_PIPELINE_STAGE_2_TRANSFER_BIT,
            VK_ACCESS_2_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_2_TRANSFER_BIT,
            VK_ACCESS_2_TRANSFER_READ_BIT,
            i,
            1);

        if (mipWidth > 1) mipWidth /= 2;
        if (mipHeight > 1) mipHeight /= 2;
    }

    VulkanUtility::transitionImageLayout(
        *commandBuffer,
        image,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_PIPELINE_STAGE_2_TRANSFER_BIT,
        VK_ACCESS_2_TRANSFER_READ_BIT,
        VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
        VK_ACCESS_2_SHADER_READ_BIT,
        mipLevels - 1,
        1);

    commandBuffer->end();

    VkCommandBuffer cmd = commandBuffer->getHandle();
    VkSubmitInfo submitInfo{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1,
        .pCommandBuffers = &cmd,
    };

    vkQueueSubmit(m_graphicsQueue, 1, &submitInfo, VK_NULL_HANDLE);
    vkQueueWaitIdle(m_graphicsQueue);

    tex->image.setLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

std::shared_ptr<CommandBuffer> VulkanDevice::getCommandBuffer()
{
    auto* frameContext = getCurrentFrameContext();
    return frameContext->commandBuffer;
}

bool VulkanDevice::beginFrame()
{
    // The surface size is checked every frame rather than on window events,
    // and an out of date swapchain is recreated and acquired once more
    VulkanResult result = VulkanResult::Ok();
    for (int tryCount = 0; tryCount < 2; tryCount++) {
        const uint32_t width = uint32_t(m_window->getFramebufferWidth());
        const uint32_t height = uint32_t(m_window->getFramebufferHeight());
        if (m_swapchain->isOutOfDate() || m_swapchain->hasResized(width, height)) {
            result = recreateSwapchain();
            if (result.isErr()) {
                break;
            }
        }

        result = acquireNextImage();
        if (result.isOk() || !m_swapchain->isOutOfDate()) {
            break;
        }
    }

    if (result.isErr()) {
        // Avoid spinning while no image can be acquired (e.g. the window is minimized)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        return false;
    }

    m_resourceUploader->submitAndWait();

    // The previous contents are discarded, as every frame redraws the swapchain image
    auto& commandBuffer = *getCurrentFrameContext()->commandBuffer;
    commandBuffer.begin();
    commandBuffer.transitionSwapchainImage(ResourceState::Undefined,
                                           ResourceState::ColorAttachment);
    if (VulkanImage* depthBuffer = getDepthBuffer()) {
        commandBuffer.transitionImage(*depthBuffer, ResourceState::Undefined,
                                      ResourceState::DepthStencilAttachment);
    }
    return true;
}

void VulkanDevice::endFrame()
{
    auto& commandBuffer = *getCurrentFrameContext()->commandBuffer;
    commandBuffer.transitionSwapchainImage(ResourceState::ColorAttachment,
                                           ResourceState::Present);
    commandBuffer.end();

    submitPresent();
}

#if OCF_ENABLE_IMGUI
std::unique_ptr<ImGuiBackend> VulkanDevice::createImGuiBackend()
{
    return std::make_unique<VulkanImGuiBackend>(*this);
}
#endif

VulkanResult VulkanDevice::createLogicalDevice()
{
    VkPhysicalDevice physicalDevice = m_context.getPhysicalDevice();
    const QueueFamilyIndices indices = VulkanUtility::findQueueFamilies(physicalDevice);

    float queuePriority = 1.0f;
    VkDeviceQueueCreateInfo queueCreateInfo{};
    queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    queueCreateInfo.queueFamilyIndex = indices.graphicsFamily.value();
    queueCreateInfo.queueCount = 1;
    queueCreateInfo.pQueuePriorities = &queuePriority;

    // Extension settings
    buildFeatures();
    std::vector<const char*> deviceExtensions = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME,
        // Enable the extension to switch to a right-handed coordinate system
        VK_KHR_MAINTENANCE1_EXTENSION_NAME,
    };

    VkDeviceCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    createInfo.queueCreateInfoCount = 1;
    createInfo.pQueueCreateInfos = &queueCreateInfo;
    createInfo.enabledExtensionCount = uint32_t(deviceExtensions.size());
    createInfo.ppEnabledExtensionNames = deviceExtensions.data();

    createInfo.pNext = &m_physicalDeviceFeatures;
    createInfo.pEnabledFeatures = nullptr;

    VkResult result = vkCreateDevice(physicalDevice, &createInfo, nullptr, &m_device);
    if (result != VK_SUCCESS) {
        return VulkanResult::Err(VK_ERROR(result, "Failed to create logical device"));
    }

    vkGetDeviceQueue(m_device, indices.graphicsFamily.value(), 0, &m_graphicsQueue);

    return VulkanResult::Ok();
}

VulkanResult VulkanDevice::createMemoryAllocator()
{
    VmaAllocatorCreateInfo createInfo{
        .physicalDevice = m_context.getPhysicalDevice(),
        .device = m_device,
        .instance = m_context.getInstance(),
        .vulkanApiVersion = VK_API_VERSION_1_3,
    };

    VkResult result = vmaCreateAllocator(&createInfo, &m_allocator);
    if (result != VK_SUCCESS) {
        return VulkanResult::Err(VK_ERROR(result, "Failed to create memory allocator"));
    }

    return VulkanResult::Ok();
}

VulkanResult VulkanDevice::createCommandPool()
{
    const QueueFamilyIndices indices =
        VulkanUtility::findQueueFamilies(m_context.getPhysicalDevice());

    VkCommandPoolCreateInfo commandPoolCreateInfo{
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
    };
    commandPoolCreateInfo.queueFamilyIndex = indices.graphicsFamily.value();
    commandPoolCreateInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

    VkResult result =
        vkCreateCommandPool(m_device, &commandPoolCreateInfo, nullptr, &m_commandPool);

    if (result != VK_SUCCESS) {
        return VulkanResult::Err(VK_ERROR(result, "Failed to create command pool"));
    }

    return VulkanResult::Ok();
}

VulkanResult VulkanDevice::createDescriptorPool()
{
    std::vector<VkDescriptorPoolSize> poolSize = {
        {
            .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .descriptorCount = 0x1000,
        },
        {
            .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .descriptorCount = 0x1000,
        }
    };
    VkDescriptorPoolCreateInfo poolInfo{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
        .maxSets = 0x1000,
        .poolSizeCount = uint32_t(poolSize.size()),
        .pPoolSizes = poolSize.data()
    };

    VkResult result = vkCreateDescriptorPool(m_device, &poolInfo, nullptr, &m_descriptorPool);
    if (result != VK_SUCCESS) {
        return VulkanResult::Err(VK_ERROR(result, "Failed to create descriptor pool"));
    }

    return VulkanResult::Ok();
}

VkDescriptorSet VulkanDevice::allocateDescriptorSet(VkDescriptorSetLayout layout)
{
    VkDescriptorSetAllocateInfo allocInfo{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = m_descriptorPool,
        .descriptorSetCount = 1,
        .pSetLayouts = &layout,
    };

    VkDescriptorSet descriptorSet;
    if (vkAllocateDescriptorSets(m_device, &allocInfo, &descriptorSet) != VK_SUCCESS) {
        OCF_LOG_ERROR("Failed to allocate descriptor set");
    }
    return descriptorSet;
}

void VulkanDevice::freeDescriptorSet(VkDescriptorSet descriptorSet)
{
    vkFreeDescriptorSets(m_device, m_descriptorPool, 1, &descriptorSet);
}

void VulkanDevice::setDebugObjectName(void* objectHandle, VkObjectType type, const char* name)
{
    m_context.setDebugObjectName(m_device, objectHandle, type, name);
}

VulkanResult VulkanDevice::recreateSwapchain()
{
    VulkanResult result = m_swapchain->recreate(uint32_t(m_window->getFramebufferWidth()),
                                                uint32_t(m_window->getFramebufferHeight()));
    if (result.isErr()) {
        return result;
    }

    // The default render target reads the swapchain extent when it begins rendering, so only
    // the depth buffer is resized. The texture keeps its handle, which the renderer holds, and
    // its image is recreated in place: the swapchain recreation waited for the GPU to be idle.
    if (m_depthBufferHandle) {
        initDepthImage(handle_cast<VulkanTexture*>(m_depthBufferHandle)->image,
                       m_swapchain->getExtent());
    }

    return result;
}

VulkanResult VulkanDevice::acquireNextImage()
{
    auto* frame = getCurrentFrameContext();
    auto fence = frame->inFlightFence;
    vkWaitForFences(m_device, 1, &fence, VK_TRUE, UINT64_MAX);

    // The last submission of this frame context has completed, so its command buffer releases
    // the resources it used. Those destroyed in the meantime go with their last reference.
    m_completedFrameNumber = std::max(m_completedFrameNumber, frame->frameNumber);
    frame->commandBuffer->releaseResources();
    m_pipelineCache->gc(m_currentFrameNumber, m_completedFrameNumber);

    auto result = m_swapchain->acquireNextImage();
    if (result.isOk()) {
        vkResetFences(m_device, 1, &fence);
    }
    else {
        // VK_ERROR_OUT_OF_DATE_KHR marks the swapchain, so that beginFrame() recreates it
        assert(result.unwrapErr().result != VK_ERROR_DEVICE_LOST);
    }

    // On failure the fence stays signaled, so the frame can be retried
    return result;
}

void VulkanDevice::submitPresent()
{
    auto& frame = m_frameContext[getCurrentFrameIndex()];

    VkPipelineStageFlags waitStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submitInfo{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
    };
    // Get current frame semaphore
    VkSemaphore renderCompleteSemaphore = m_swapchain->getRenderCompleteSemaphore();
    VkSemaphore presentCompleteSemaphore = m_swapchain->getPresentCompleteSemaphore();

    VkCommandBuffer commandBuffer = frame.commandBuffer->getHandle();
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &commandBuffer;
    submitInfo.pWaitDstStageMask = &waitStageMask;
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = &presentCompleteSemaphore;
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = &renderCompleteSemaphore;
    auto result = vkQueueSubmit(m_graphicsQueue, 1, &submitInfo, frame.inFlightFence);
    assert(result != VK_ERROR_DEVICE_LOST);

    frame.frameNumber = m_currentFrameNumber++;

    m_swapchain->queuePresent(m_graphicsQueue);
    advanceFrame();
}

std::shared_ptr<VulkanCommandBuffer> VulkanDevice::createCommandBuffer()
{
    VkCommandBufferAllocateInfo commandAI{
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = m_commandPool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = 1,
    };
    VkCommandBuffer commandBuffer;
    vkAllocateCommandBuffers(m_device, &commandAI, &commandBuffer);

    return std::make_shared<VulkanCommandBuffer>(*this, commandBuffer);
}

void VulkanDevice::createFrameContexts()
{
    m_frameContext.resize(MAX_FRAMES_IN_FLIGHT);
    for (auto& frame : m_frameContext) {
        frame.commandBuffer = createCommandBuffer();
        VkFenceCreateInfo fenceCI{
            .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
            .flags = VK_FENCE_CREATE_SIGNALED_BIT};
        vkCreateFence(m_device, &fenceCI, nullptr, &frame.inFlightFence);
    }
}

void VulkanDevice::destroyFrameContexts()
{
    for (auto& frame : m_frameContext) {
        vkDestroyFence(m_device, frame.inFlightFence, nullptr);
    }
    m_frameContext.clear();
}

VulkanDevice::FrameContext* VulkanDevice::getCurrentFrameContext()
{
    return &m_frameContext[m_currentFrameIndex];
}

void VulkanDevice::advanceFrame()
{
    m_currentFrameIndex = (m_currentFrameIndex + 1) % MAX_FRAMES_IN_FLIGHT;
}

void VulkanDevice::releaseResource(VulkanResource* resource)
{
    assert(resource != nullptr && resource->m_refCount > 0 && "Releasing a destroyed resource");
    if (--resource->m_refCount == 0) {
        destroyResource(resource);
    }
}

void VulkanDevice::destroyResource(VulkanResource* resource)
{
    const HandleBase::HandleId id = resource->getHandleId();
    switch (resource->getResourceType()) {
    case VulkanResourceType::VertexBuffer:
        destroyVertexBufferNow(VertexBufferHandle{id});
        break;
    case VulkanResourceType::IndexBuffer:
        destroyIndexBufferNow(IndexBufferHandle{id});
        break;
    case VulkanResourceType::BufferObject:
        destroyBufferObjectNow(BufferObjectHandle{id});
        break;
    case VulkanResourceType::Texture:
        destroyTextureNow(TextureHandle{id});
        break;
    case VulkanResourceType::DescriptorSet:
        destroyDescriptorSetNow(DescriptorSetHandle{id});
        break;
    case VulkanResourceType::Pipeline:
        destroyPipelineNow(PipelineHandle{id});
        break;
    case VulkanResourceType::RenderTarget:
        destroyRenderTargetNow(RenderTargetHandle{id});
        break;
    }
}

void VulkanDevice::setDescriptorBinding(VulkanDescriptorSet& descriptorSet, uint32_t binding,
                                        VulkanResource* resource)
{
    // Acquired first, so that writing the same resource again does not destroy it.
    // The set is not in use by the GPU when it is written, so the previous resource is released.
    resource->acquire();
    for (auto& [setBinding, previous] : descriptorSet.bindings) {
        if (setBinding == binding) {
            releaseResource(previous);
            previous = resource;
            return;
        }
    }
    descriptorSet.bindings.emplace_back(binding, resource);
}

void VulkanDevice::buildFeatures()
{
    buildExtensionChain(m_physicalDeviceFeatures, 
                        m_vulkan11Features, m_vulkan12Features, m_vulkan13Features);

    vkGetPhysicalDeviceFeatures2(m_context.getPhysicalDevice(), &m_physicalDeviceFeatures);

    m_vulkan13Features.dynamicRendering = VK_TRUE;
    m_vulkan13Features.synchronization2 = VK_TRUE;
}

} // namespace rhi
} // namespace ocf
