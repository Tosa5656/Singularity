#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>
#include "devices.h"

namespace Singularity
{
    namespace Vulkan
    {
        class SINGULARITY_EXPORT SyncObjects
        {
        public:
            SyncObjects();
            explicit SyncObjects(const Device* device);
            ~SyncObjects() = default;

            SyncObjects(const SyncObjects&) = delete;
            SyncObjects& operator=(const SyncObjects&) = delete;
            SyncObjects(SyncObjects&&) noexcept = default;
            SyncObjects& operator=(SyncObjects&&) noexcept = default;

            vk::raii::Semaphore* GetImageAvailableSemaphore() { return &m_imageAvailableSemaphore; }
            const vk::raii::Semaphore* GetImageAvailableSemaphore() const { return &m_imageAvailableSemaphore; }
            vk::raii::Semaphore* GetRenderFinishedSemaphore() { return &m_renderFinishedSemaphore; }
            const vk::raii::Semaphore* GetRenderFinishedSemaphore() const { return &m_renderFinishedSemaphore; }
            vk::raii::Fence* GetFrameInFlightFence() { return &m_frameInFlightFence; }
            const vk::raii::Fence* GetFrameInFlightFence() const { return &m_frameInFlightFence; }
        private:
            vk::raii::Semaphore m_imageAvailableSemaphore = nullptr;
            vk::raii::Semaphore m_renderFinishedSemaphore = nullptr;
            vk::raii::Fence m_frameInFlightFence = nullptr;
        };
    }
}