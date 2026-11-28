#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>
#include "instance.h"

namespace Singularity
{
    class Window;

    namespace Vulkan
    {
        class SINGULARITY_EXPORT Surface
        {
        public:
            Surface();
            explicit Surface(Window* window, Instance* instance);
            ~Surface() = default;

            Surface(const Surface&) = delete;
            Surface& operator=(const Surface&) = delete;
            Surface(Surface&&) noexcept = default;
            Surface& operator=(Surface&&) noexcept = default;

            vk::raii::SurfaceKHR* GetSurface() { return &m_surface; }
            const vk::raii::SurfaceKHR* GetSurface() const { return &m_surface; }
        private:
            vk::raii::SurfaceKHR m_surface = nullptr;
        };
    }
}