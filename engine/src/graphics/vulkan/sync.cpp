#include "singularity/graphics/vulkan/sync.h"
#include "singularity/utils/logger.h"

#include <stdexcept>
#include <string>

namespace Singularity
{
    namespace Vulkan
    {
        SyncObjects::SyncObjects(const Device* device, size_t imageCount)
        {
            if (!device || !device->GetDevice())
                throw std::runtime_error("Cannot create frame synchronization objects without a logical device");

            m_device = device->GetDevice();
            m_imageAvailableSemaphores.reserve(MaxFramesInFlight);
            m_inFlightFences.reserve(MaxFramesInFlight);

            for (uint32_t i = 0; i < MaxFramesInFlight; ++i)
            {
                m_imageAvailableSemaphores.emplace_back(*device->GetDevice(), vk::SemaphoreCreateInfo());

                vk::FenceCreateInfo fenceInfo;
                fenceInfo.flags = vk::FenceCreateFlagBits::eSignaled;
                m_inFlightFences.emplace_back(*device->GetDevice(), fenceInfo);
            }

            ResizeImages(imageCount);

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan frame synchronization objects for " +
                std::to_string(MaxFramesInFlight) + " frames in flight");
#endif
        }

        void SyncObjects::ResizeImages(size_t imageCount)
        {
            if (imageCount > 0 && !m_device)
                throw std::runtime_error("Cannot create swapchain synchronization objects without a logical device");

            m_renderFinishedSemaphores.clear();
            m_renderFinishedSemaphores.reserve(imageCount);
            for (size_t i = 0; i < imageCount; ++i)
                m_renderFinishedSemaphores.emplace_back(*m_device, vk::SemaphoreCreateInfo());

            m_imagesInFlight.assign(imageCount, vk::Fence{});
        }

        vk::Fence SyncObjects::GetImageInFlight(uint32_t imageIndex) const
        {
            if (imageIndex >= m_imagesInFlight.size())
                throw std::out_of_range("Swapchain image index is out of range for in-flight image tracking");

            return m_imagesInFlight[imageIndex];
        }

        void SyncObjects::SetImageInFlight(uint32_t imageIndex, vk::Fence fence)
        {
            if (imageIndex >= m_imagesInFlight.size())
                throw std::out_of_range("Swapchain image index is out of range for in-flight image tracking");

            m_imagesInFlight[imageIndex] = fence;
        }
    }
}
