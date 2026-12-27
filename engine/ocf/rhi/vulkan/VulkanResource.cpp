// SPDX-License-Identifier: MIT
#include "ocf/rhi/vulkan/VulkanResource.h"

#include "ocf/rhi/vulkan/VulkanDevice.h"

namespace ocf::rhi {

void VulkanResourceList::releaseAll(VulkanDevice& device)
{
    // Moved out first: releasing may destroy resources that release others
    std::vector<VulkanResource*> resources;
    resources.swap(m_resources);
    for (VulkanResource* resource : resources) {
        device.releaseResource(resource);
    }
}

} // namespace ocf::rhi
