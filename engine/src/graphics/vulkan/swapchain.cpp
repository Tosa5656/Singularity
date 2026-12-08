#include "singularity/graphics/vulkan/swapchain.h"
#include "singularity/graphics/window.h"
#include "singularity/utils/logger.h"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <string>

namespace Singularity
{
    namespace Vulkan
    {
        SwapChain::SwapChain() = default;

        SwapChain::SwapChain(Window* window,
                             PhysicalDevice* physicalDevice,
                             const Device& device,
                             const Surface& surface,
                             const SwapChainSupportDetails& support)
        {
            Create(window, physicalDevice, device, surface, support);
        }

        void SwapChain::Create(Window* window,
                               PhysicalDevice* physicalDevice,
                               const Device& device,
                               const Surface& surface,
                               const SwapChainSupportDetails& support)
        {
            if (!physicalDevice || !physicalDevice->GetDevice())
                throw std::runtime_error("Cannot create a swap chain without a physical device");
            if (!device.GetDevice())
                throw std::runtime_error("Cannot create a swap chain without a logical device");

            const vk::raii::SurfaceKHR* vkSurface = surface.GetSurface();
            if (!vkSurface)
                throw std::runtime_error("Cannot create a swap chain without a Vulkan surface");

            const vk::SurfaceKHR surfaceHandle = *vkSurface;
            if (!surfaceHandle)
                throw std::runtime_error("Cannot create a swap chain without a Vulkan surface");

            m_window = window;
            m_physicalDevice = physicalDevice;
            m_device = &device;
            m_surface = &surface;

            m_support = support.IsUsable() ? support : QuerySupport(*physicalDevice->GetDevice(), *vkSurface);
            if (!m_support.IsUsable())
                throw std::runtime_error("Swap chain is not supported by the selected physical device and surface");

            m_surfaceFormat = ChooseSurfaceFormat(m_support.formats);
            const vk::PresentModeKHR presentMode = ChoosePresentMode(m_support.presentModes);
            m_extent = ChooseExtent(m_support.capabilities, window);
            const uint32_t imageCount = ChooseImageCount(m_support.capabilities);

            const uint32_t graphicsIndex = device.GetGraphicsQueueFamilyIndex();
            const uint32_t presentIndex = device.GetPresentQueueFamilyIndex();
            const bool differentFamilies = graphicsIndex != presentIndex;
            const uint32_t queueFamilyIndices[] = {graphicsIndex, presentIndex};

            vk::SwapchainCreateInfoKHR createInfo;
            createInfo.surface = static_cast<vk::SurfaceKHR>(*vkSurface);
            createInfo.minImageCount = imageCount;
            createInfo.imageFormat = m_surfaceFormat.format;
            createInfo.imageColorSpace = m_surfaceFormat.colorSpace;
            createInfo.imageExtent = m_extent;
            createInfo.imageArrayLayers = 1;
            createInfo.imageUsage = vk::ImageUsageFlagBits::eColorAttachment;
            if (!(m_support.capabilities.supportedUsageFlags & vk::ImageUsageFlagBits::eTransferDst))
                throw std::runtime_error("Surface does not support render target presentation transfers");
            if (!(physicalDevice->GetDevice()->getFormatProperties(m_surfaceFormat.format).optimalTilingFeatures &
                  vk::FormatFeatureFlagBits::eBlitDst))
                throw std::runtime_error("Swap chain format does not support render target blits");
            createInfo.imageUsage |= vk::ImageUsageFlagBits::eTransferDst;
            createInfo.imageSharingMode = differentFamilies ? vk::SharingMode::eConcurrent : vk::SharingMode::eExclusive;
            createInfo.queueFamilyIndexCount = differentFamilies ? 2u : 0u;
            createInfo.pQueueFamilyIndices = differentFamilies ? queueFamilyIndices : nullptr;
            createInfo.preTransform = m_support.capabilities.currentTransform;
            createInfo.compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque;
            createInfo.presentMode = presentMode;
            createInfo.clipped = true;
            createInfo.oldSwapchain = nullptr;

            m_swapChain = vk::raii::SwapchainKHR(*device.GetDevice(), createInfo);
            m_images = m_swapChain.getImages();

            vk::ImageViewCreateInfo viewInfo;
            viewInfo.viewType = vk::ImageViewType::e2D;
            viewInfo.format = m_surfaceFormat.format;
            viewInfo.subresourceRange.aspectMask = vk::ImageAspectFlagBits::eColor;
            viewInfo.subresourceRange.baseMipLevel = 0;
            viewInfo.subresourceRange.levelCount = 1;
            viewInfo.subresourceRange.baseArrayLayer = 0;
            viewInfo.subresourceRange.layerCount = 1;

            m_imageViews.clear();
            m_imageViews.reserve(m_images.size());
            for (vk::Image image : m_images)
            {
                viewInfo.image = image;
                m_imageViews.emplace_back(*device.GetDevice(), viewInfo);
            }

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan swap chain with " + std::to_string(m_images.size()) + " images");
#endif
        }

        void SwapChain::Cleanup()
        {
            m_imageViews.clear();
            m_images.clear();
            m_swapChain = nullptr;

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Vulkan swap chain removed");
#endif
        }

        bool SwapChain::Recreate()
        {
#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Recreating Vulkan swap chain...");
#endif

            if (!m_window || !m_device || !m_device->GetDevice() ||
                !m_physicalDevice || !m_physicalDevice->GetDevice() ||
                !m_surface || !m_surface->GetSurface())
                return false;

            uint32_t width = 0;
            uint32_t height = 0;
            m_window->GetPixelSize(width, height);
            if (width == 0 || height == 0)
                return false;

            m_device->GetDevice()->waitIdle();

            Cleanup();
            Create(m_window, m_physicalDevice, *m_device, *m_surface);

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Vulkan swap chain recreated");
#endif
            return true;
        }

        SwapChainSupportDetails SwapChain::QuerySupport(const vk::raii::PhysicalDevice& physicalDevice,
                                                        const vk::raii::SurfaceKHR& surface)
        {
            SwapChainSupportDetails details;
            details.capabilities = physicalDevice.getSurfaceCapabilitiesKHR(surface);
            details.formats = physicalDevice.getSurfaceFormatsKHR(surface);
            details.presentModes = physicalDevice.getSurfacePresentModesKHR(surface);
            return details;
        }

        vk::SurfaceFormatKHR SwapChain::ChooseSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& formats)
        {
            const auto it = std::ranges::find_if(formats, [](const vk::SurfaceFormatKHR& format)
            {
                return format.format == vk::Format::eB8G8R8A8Srgb &&
                       format.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear;
            });

            return it != formats.end() ? *it : formats.front();
        }

        vk::PresentModeKHR SwapChain::ChoosePresentMode(const std::vector<vk::PresentModeKHR>& presentModes)
        {
            const auto contains = [&presentModes](vk::PresentModeKHR mode)
            {
                return std::ranges::find(presentModes, mode) != presentModes.end();
            };

            if (contains(vk::PresentModeKHR::eMailbox))
                return vk::PresentModeKHR::eMailbox;
            if (contains(vk::PresentModeKHR::eFifo))
                return vk::PresentModeKHR::eFifo;
            if (!presentModes.empty())
                return presentModes.front();

            throw std::runtime_error("No supported Vulkan present modes found");
        }

        vk::Extent2D SwapChain::ChooseExtent(const vk::SurfaceCapabilitiesKHR& capabilities, const Window* window)
        {
            if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max())
                return capabilities.currentExtent;

            uint32_t width = 0;
            uint32_t height = 0;
            if (window)
                window->GetPixelSize(width, height);

            return vk::Extent2D(
                std::clamp(width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
                std::clamp(height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height));
        }

        uint32_t SwapChain::ChooseImageCount(const vk::SurfaceCapabilitiesKHR& capabilities)
        {
            uint32_t imageCount = std::max(3u, capabilities.minImageCount);
            if (capabilities.maxImageCount != 0 && imageCount > capabilities.maxImageCount)
                imageCount = capabilities.maxImageCount;
            return imageCount;
        }
    }
}
