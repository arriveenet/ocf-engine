// SPDX-License-Identifier: MIT
#pragma once

#include "ocf/rhi/Handle.h"

#include <cassert>
#include <cstdint>
#include <vector>

namespace ocf::rhi {

class VulkanDevice;

/** The handle objects whose lifetime is reference counted */
enum class VulkanResourceType : uint8_t {
    VertexBuffer,
    IndexBuffer,
    BufferObject,
    Texture,
    DescriptorSet,
    Pipeline,
    RenderTarget,
};

/**
 * Base of the handle objects that the GPU may still use after they are destroyed.
 *
 * A resource starts with one reference, owned by its handle. destroyXxx() drops that reference;
 * command buffers, descriptor sets, render targets and the resource uploader take their own
 * while they use the resource. VulkanDevice destroys it when the last reference is released.
 *
 * Not virtual: the device destroys it according to its type, as the handle allocator needs the
 * concrete type.
 */
class VulkanResource {
public:
    VulkanResource(const VulkanResource&) = delete;
    VulkanResource& operator=(const VulkanResource&) = delete;

    VulkanResourceType getResourceType() const noexcept { return m_type; }
    HandleBase::HandleId getHandleId() const noexcept { return m_handleId; }
    uint32_t getRefCount() const noexcept { return m_refCount; }

    /** Takes a reference. Release it with VulkanDevice::releaseResource() */
    void acquire() noexcept
    {
        assert(m_refCount > 0 && "Acquiring a destroyed resource");
        m_refCount++;
    }

protected:
    explicit VulkanResource(VulkanResourceType type) noexcept
        : m_type(type)
    {
    }
    ~VulkanResource() = default;

private:
    friend class VulkanDevice;

    uint32_t m_refCount = 1; // The reference of the handle
    HandleBase::HandleId m_handleId = HandleBase::nullid;
    VulkanResourceType m_type;
};

/**
 * References taken by a user of resources, e.g. a command buffer until the GPU has executed it.
 * Each add() takes a reference; releaseAll() releases them through the device.
 */
class VulkanResourceList {
public:
    VulkanResourceList() = default;
    ~VulkanResourceList() { assert(m_resources.empty() && "Resources were not released"); }

    VulkanResourceList(const VulkanResourceList&) = delete;
    VulkanResourceList& operator=(const VulkanResourceList&) = delete;

    void add(VulkanResource* resource)
    {
        // A draw loop binds the same pipeline and descriptor sets in a row
        if (resource == nullptr || (!m_resources.empty() && m_resources.back() == resource)) {
            return;
        }
        resource->acquire();
        m_resources.push_back(resource);
    }

    void releaseAll(VulkanDevice& device);

    bool empty() const noexcept { return m_resources.empty(); }

private:
    std::vector<VulkanResource*> m_resources;
};

} // namespace ocf::rhi
