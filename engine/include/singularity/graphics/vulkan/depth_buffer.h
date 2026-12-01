#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>

#include "buffer.h"
#include "devices.h"

#include <vector>

namespace Singularity
{
    namespace Vulkan
    {
        class SINGULARITY_EXPORT DepthBuffer
        {
        public:
            DepthBuffer() noexcept = default;
            DepthBuffer(Allocator* allocator,
                        Device* device,
                        vk::Extent2D extent,
                        vk::Format format);
            ~DepthBuffer();

            DepthBuffer(const DepthBuffer&) = delete;
            DepthBuffer& operator=(const DepthBuffer&) = delete;
            DepthBuffer(DepthBuffer&& other) noexcept;
            DepthBuffer& operator=(DepthBuffer&& other) noexcept;

            void Create(Allocator* allocator,
                        Device* device,
                        vk::Extent2D extent,
                        vk::Format format);
            void Release() noexcept;

            [[nodiscard]] vk::Image GetImage() const noexcept { return static_cast<vk::Image>(m_image); }
            [[nodiscard]] vk::raii::ImageView* GetImageView() noexcept { return &m_imageView; }
            [[nodiscard]] const vk::raii::ImageView* GetImageView() const noexcept { return &m_imageView; }
            [[nodiscard]] vk::Format GetFormat() const noexcept { return m_format; }
            [[nodiscard]] vk::Extent2D GetExtent() const noexcept { return m_extent; }
            [[nodiscard]] vk::ImageAspectFlags GetAspectMask() const noexcept;
            [[nodiscard]] bool IsValid() const noexcept { return m_image != VK_NULL_HANDLE; }
            explicit operator bool() const noexcept { return IsValid(); }

            [[nodiscard]] static vk::Format FindSupportedFormat(
                const vk::raii::PhysicalDevice& physicalDevice,
                const std::vector<vk::Format>& candidates,
                vk::ImageTiling tiling,
                vk::FormatFeatureFlags features);
            [[nodiscard]] static vk::Format FindDepthFormat(
                const vk::raii::PhysicalDevice& physicalDevice);
            [[nodiscard]] static bool HasStencilComponent(vk::Format format) noexcept;

        private:
            VmaAllocator m_allocator = nullptr;
            Device* m_device = nullptr;
            VmaAllocation m_allocation = nullptr;
            VkImage m_image = VK_NULL_HANDLE;
            vk::raii::ImageView m_imageView = nullptr;
            vk::Format m_format = vk::Format::eUndefined;
            vk::Extent2D m_extent{};
        };
    }
}