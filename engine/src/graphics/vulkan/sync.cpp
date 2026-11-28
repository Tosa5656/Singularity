#include "singularity/graphics/vulkan/sync.h"

#include <iostream>
#include <stdexcept>

namespace Singularity
{
    namespace Vulkan
    {
        SyncObjects::SyncObjects() = default;

        SyncObjects::SyncObjects(const Device* device)
        {
            if (!device || !device->GetDevice())
                throw std::runtime_error("Cannot create frame synchronization objects without a logical device");

            m_imageAvailableSemaphore = vk::raii::Semaphore(*device->GetDevice(), vk::SemaphoreCreateInfo());
            m_renderFinishedSemaphore = vk::raii::Semaphore(*device->GetDevice(), vk::SemaphoreCreateInfo());

            vk::FenceCreateInfo fenceInfo;
            fenceInfo.flags = vk::FenceCreateFlagBits::eSignaled;
            m_frameInFlightFence = vk::raii::Fence(*device->GetDevice(), fenceInfo);

#ifndef NDEBUG
            std::cout << "Created Vulkan frame synchronization objects" << std::endl;
#endif
        }
    }
}