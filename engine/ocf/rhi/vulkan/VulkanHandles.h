// SPDX-License-Identifier: MIT

#pragma once

#include "ocf/rhi/Device.h"

#include "ocf/rhi/vulkan/VulkanBuffer.h"
#include "ocf/rhi/vulkan/VulkanPipelineCache.h"
#include "ocf/rhi/vulkan/VulkanImage.h"
#include "ocf/rhi/vulkan/VulkanResource.h"

#include <memory>
#include <utility>
#include <vector>

namespace  ocf::rhi {

struct VulkanVertexBufferInfo : public RHIVertexBufferInfo {
    AttributeArray attributes;

    VulkanVertexBufferInfo() noexcept = default;
    VulkanVertexBufferInfo(uint8_t attributeCount, AttributeArray attributes)
    : RHIVertexBufferInfo(attributeCount)
    , attributes(attributes)
    {
    }
};

struct VulkanVertexBuffer : public RHIVertexBuffer, VulkanResource {
    Handle<RHIVertexBufferInfo> vbih;
    VulkanBuffer buffer;

    explicit VulkanVertexBuffer(Handle<RHIVertexBufferInfo> vbih) noexcept
        : VulkanResource(VulkanResourceType::VertexBuffer)
        , vbih(vbih)
    {
    }
};

struct VulkanIndexBuffer : public RHIIndexBuffer, VulkanResource {
    VulkanBuffer buffer;

    VulkanIndexBuffer() noexcept
        : VulkanResource(VulkanResourceType::IndexBuffer)
    {
    }
};

struct VulkanBufferObject : public RHIBufferObject, VulkanResource {
    VulkanBuffer buffer;

    VulkanBufferObject() noexcept
        : VulkanResource(VulkanResourceType::BufferObject)
    {
    }
};

struct VulkanDescriptorSetLayout : public RHIDescriptorSetLayout {
    struct VK {
        VkDescriptorSetLayout id = VK_NULL_HANDLE;
    } vk;

    DescriptorSetLayout layout;
};

struct VulkanDescriptorSet : public RHIDescriptorSet, VulkanResource {
    struct VK {
        VkDescriptorSet id = VK_NULL_HANDLE;
    } vk;

    /** The resource written to each binding, referenced while the set may use it */
    std::vector<std::pair<uint32_t, VulkanResource*>> bindings;

    VulkanDescriptorSet() noexcept
        : VulkanResource(VulkanResourceType::DescriptorSet)
    {
    }
};

struct VulkanTexture : public RHITexture, VulkanResource {
    VulkanImage image;
    TextureUsage usage = TextureUsage::Default;

    VulkanTexture() noexcept
        : VulkanResource(VulkanResourceType::Texture)
    {
    }
};

/** Owns a VkShaderModule, shared by the shader module handle and the pipelines built from it */
class VulkanShaderModuleObject {
public:
    VulkanShaderModuleObject(VkDevice device, VkShaderModule module, uint32_t id)
        : m_device(device)
        , m_module(module)
        , m_id(id)
    {
    }

    ~VulkanShaderModuleObject()
    {
        if (m_module != VK_NULL_HANDLE) {
            vkDestroyShaderModule(m_device, m_module, nullptr);
        }
    }

    VulkanShaderModuleObject(const VulkanShaderModuleObject&) = delete;
    VulkanShaderModuleObject& operator=(const VulkanShaderModuleObject&) = delete;

    VkShaderModule get() const noexcept { return m_module; }

    /** Identifies the module in pipeline cache keys. Never reused, unlike the Vulkan handle. */
    uint32_t getId() const noexcept { return m_id; }

private:
    VkDevice m_device = VK_NULL_HANDLE;
    VkShaderModule m_module = VK_NULL_HANDLE;
    uint32_t m_id = 0;
};

struct VulkanShaderModule : public RHIShaderModule {
    std::shared_ptr<VulkanShaderModuleObject> module;
};

/**
 * A pipeline description. The VkPipeline depends on the attachment formats of the render target,
 * so it is looked up in the device's VulkanPipelineCache by the full state when bound.
 */
struct VulkanPipeline : public RHIPipeline, VulkanResource {
    /** Everything needed to build a VkPipeline, apart from the attachment formats */
    struct Description {
        std::shared_ptr<VulkanShaderModuleObject> vertexShader;
        std::shared_ptr<VulkanShaderModuleObject> fragmentShader;
        const char* vertexEntryPoint = "main";
        const char* fragmentEntryPoint = "main";
        VulkanPipelineCache::PipelineKey key{}; ///< The attachment formats are set when bound
    };

    struct VK {
        VkPipelineLayout layout = VK_NULL_HANDLE;
    } vk;

    // On the heap, as the key does not fit in the handle allocator's buckets
    std::unique_ptr<Description> description;

    VulkanPipeline() noexcept
        : VulkanResource(VulkanResourceType::Pipeline)
    {
    }
};

struct VulkanRenderTarget : public RHIRenderTarget, VulkanResource {
    /** Draws into the current swapchain image and the depth buffer of the device */
    bool isDefault = false;
    /** Referenced by the render target, so they outlive it even if destroyed first */
    VulkanTexture* color = nullptr;
    VulkanTexture* depth = nullptr;
    bool colorSampleable = false; ///< The color image becomes shader readable after a pass
    bool depthSampleable = false; ///< The depth image becomes shader readable after a pass

    VulkanRenderTarget() noexcept
        : VulkanResource(VulkanResourceType::RenderTarget)
    {
    }
    VulkanRenderTarget(uint32_t width, uint32_t height) noexcept
        : RHIRenderTarget(width, height)
        , VulkanResource(VulkanResourceType::RenderTarget)
    {
    }
};

} // namespace ocf::rhi
