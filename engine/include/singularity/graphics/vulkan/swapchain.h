#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>
#include "devices.h"
#include "surface.h"

#include <cstdint>
#include <vector>

namespace Singularity
{
    class Window;

    namespace Vulkan
    {
        struct SINGULARITY_EXPORT SwapChainSupportDetails
        {
            vk::SurfaceCapabilitiesKHR capabilities;
            std::vector<vk::SurfaceFormatKHR> formats;
            std::vector<vk::PresentModeKHR> presentModes;

            bool IsUsable() const { return !formats.empty() && !presentModes.empty(); }
        };

        class SINGULARITY_EXPORT SwapChain
        {
        public:
            SwapChain();
            explicit SwapChain(Window* window,
                               PhysicalDevice* physicalDevice,
                               const Device& device,
                               const Surface& surface,
                               const SwapChainSupportDetails& support = SwapChainSupportDetails());
            ~SwapChain() = default;

            SwapChain(const SwapChain&) = delete;
            SwapChain& operator=(const SwapChain&) = delete;
            SwapChain(SwapChain&&) noexcept = default;
            SwapChain& operator=(SwapChain&&) noexcept = default;

            void Cleanup();
            bool Recreate();

            static SwapChainSupportDetails QuerySupport(const vk::raii::PhysicalDevice& physicalDevice,
                                                        const vk::raii::SurfaceKHR& surface);

            vk::raii::SwapchainKHR* GetSwapChain() { return &m_swapChain; }
            const vk::raii::SwapchainKHR* GetSwapChain() const { return &m_swapChain; }

            const std::vector<vk::Image>& GetImages() const { return m_images; }
            const std::vector<vk::raii::ImageView>& GetImageViews() const { return m_imageViews; }

            const SwapChainSupportDetails& GetSupport() const { return m_support; }
            vk::SurfaceFormatKHR GetSurfaceFormat() const { return m_surfaceFormat; }
            vk::Extent2D GetExtent() const { return m_extent; }
            uint32_t GetImageCount() const { return static_cast<uint32_t>(m_images.size()); }
        private:
            void Create(Window* window,
                        PhysicalDevice* physicalDevice,
                        const Device& device,
                        const Surface& surface,
                        const SwapChainSupportDetails& support = SwapChainSupportDetails());

            static vk::SurfaceFormatKHR ChooseSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& formats);
            static vk::PresentModeKHR ChoosePresentMode(const std::vector<vk::PresentModeKHR>& presentModes);
            static vk::Extent2D ChooseExtent(const vk::SurfaceCapabilitiesKHR& capabilities, const Window* window);
            static uint32_t ChooseImageCount(const vk::SurfaceCapabilitiesKHR& capabilities);

            vk::raii::SwapchainKHR m_swapChain = nullptr;
            std::vector<vk::Image> m_images;
            std::vector<vk::raii::ImageView> m_imageViews;

            SwapChainSupportDetails m_support;
            vk::SurfaceFormatKHR m_surfaceFormat;
            vk::Extent2D m_extent;

            Window* m_window = nullptr;
            PhysicalDevice* m_physicalDevice = nullptr;
            const Device* m_device = nullptr;
            const Surface* m_surface = nullptr;
        };
    }
}