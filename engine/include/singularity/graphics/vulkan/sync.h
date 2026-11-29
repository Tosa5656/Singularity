#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan sync objects require SINGULARITY_ENABLE_VULKAN"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>
#include "devices.h"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace Singularity
{
    namespace Vulkan
    {
        inline constexpr uint32_t MaxFramesInFlight = 2;

        class SINGULARITY_EXPORT SyncObjects
        {
        public:
            SyncObjects() = default;
            explicit SyncObjects(const Device* device, size_t imageCount = 0);
            ~SyncObjects() = default;

            SyncObjects(const SyncObjects&) = delete;
            SyncObjects& operator=(const SyncObjects&) = delete;
            SyncObjects(SyncObjects&&) noexcept = default;
            SyncObjects& operator=(SyncObjects&&) noexcept = default;

            [[nodiscard]] vk::raii::Semaphore* GetImageAvailableSemaphore(uint32_t frameIndex = 0)
            {
                return &At(m_imageAvailableSemaphores, frameIndex, "image-available semaphore");
            }
            [[nodiscard]] const vk::raii::Semaphore* GetImageAvailableSemaphore(uint32_t frameIndex = 0) const
            {
                return &At(m_imageAvailableSemaphores, frameIndex, "image-available semaphore");
            }
            [[nodiscard]] vk::raii::Semaphore* GetRenderFinishedSemaphore(uint32_t imageIndex)
            {
                return &At(m_renderFinishedSemaphores, imageIndex, "render-finished semaphore");
            }
            [[nodiscard]] const vk::raii::Semaphore* GetRenderFinishedSemaphore(uint32_t imageIndex) const
            {
                return &At(m_renderFinishedSemaphores, imageIndex, "render-finished semaphore");
            }
            [[nodiscard]] vk::raii::Fence* GetInFlightFence(uint32_t frameIndex = 0)
            {
                return &At(m_inFlightFences, frameIndex, "in-flight fence");
            }
            [[nodiscard]] const vk::raii::Fence* GetInFlightFence(uint32_t frameIndex = 0) const
            {
                return &At(m_inFlightFences, frameIndex, "in-flight fence");
            }

            [[nodiscard]] uint32_t GetFrameCount() const noexcept
            {
                return static_cast<uint32_t>(m_inFlightFences.size());
            }

            void ResizeImages(size_t imageCount);
            [[nodiscard]] vk::Fence GetImageInFlight(uint32_t imageIndex) const;
            void SetImageInFlight(uint32_t imageIndex, vk::Fence fence);

        private:
            template <typename T>
            static T& At(std::vector<T>& values, uint32_t index, const char* name)
            {
                if (index >= values.size())
                    throw std::out_of_range(std::string("SyncObjects frame index is out of range for ") + name);
                return values[index];
            }

            template <typename T>
            static const T& At(const std::vector<T>& values, uint32_t index, const char* name)
            {
                if (index >= values.size())
                    throw std::out_of_range(std::string("SyncObjects frame index is out of range for ") + name);
                return values[index];
            }

            const vk::raii::Device* m_device = nullptr;
            std::vector<vk::raii::Semaphore> m_imageAvailableSemaphores;
            std::vector<vk::raii::Semaphore> m_renderFinishedSemaphores;
            std::vector<vk::raii::Fence> m_inFlightFences;
            std::vector<vk::Fence> m_imagesInFlight;
        };
    }
}
