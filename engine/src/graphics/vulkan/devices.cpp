#include "singularity/graphics/vulkan/devices.h"
#include "singularity/utils/logger.h"

#include <algorithm>
#include <cassert>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <vector>

#include <volk.h>

namespace Singularity
{
    namespace Vulkan
    {
        PhysicalDevice::PhysicalDevice() = default;

        PhysicalDevice::PhysicalDevice(Instance* instance, const vk::raii::SurfaceKHR& surface)
        {
            if (!instance)
                throw std::runtime_error("Cannot pick a physical device without a Vulkan instance");
            if (!m_pickFunction)
                throw std::runtime_error("Physical device pick function is not set");

            std::vector<vk::raii::PhysicalDevice> devices = instance->EnumeratePhysicalDevices();
            if (devices.empty())
                throw std::runtime_error("Failed to find GPUs with Vulkan support!");

            m_device = m_pickFunction(devices, surface);

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan physical device for " + GetDeviceName());
#endif
        }

        std::string PhysicalDevice::GetDeviceName()
        {
            VkPhysicalDeviceProperties props;
            vkGetPhysicalDeviceProperties(*m_device, &props);

            return props.deviceName;
        }

        vk::raii::PhysicalDevice PhysicalDevice::Pick(
            const std::vector<vk::raii::PhysicalDevice>& devices,
            const vk::raii::SurfaceKHR& surface)
        {
            int bestScore = -1;
            size_t bestIndex = 0;

            for (size_t i = 0; i < devices.size(); ++i)
            {
                const int score = RateDevice(devices[i], surface);
                if (score > bestScore)
                {
                    bestScore = score;
                    bestIndex = i;
                }
            }

            if (bestScore < 0)
                throw std::runtime_error("Failed to find a suitable GPU!");

            return devices[bestIndex];
        }

        int PhysicalDevice::RateDevice(const vk::raii::PhysicalDevice& device, const vk::raii::SurfaceKHR& surface)
        {
            auto properties = device.getProperties();
            auto features = device.getFeatures();
            auto queueFamilies = device.getQueueFamilyProperties();

            if (!features.geometryShader) return -1;
            if (!features.samplerAnisotropy) return -1;

            auto availableExtensions = device.enumerateDeviceExtensionProperties();
            for (const char* requiredExtension : GetRequiredExtensions())
            {
                bool found = false;
                for (const auto& availableExtension : availableExtensions)
                {
                    if (std::string_view(availableExtension.extensionName) == requiredExtension)
                    {
                        found = true;
                        break;
                    }
                }
                if (!found) return -1;
            }

            bool hasGraphics = false;
            bool hasPresent = false;

            for (uint32_t i = 0; i < queueFamilies.size(); ++i)
            {
                if (queueFamilies[i].queueFlags & vk::QueueFlagBits::eGraphics)
                    hasGraphics = true;
                if (device.getSurfaceSupportKHR(i, surface))
                    hasPresent = true;
            }
            if (!hasGraphics || !hasPresent) return -1;

            auto formats = device.getSurfaceFormatsKHR(surface);
            auto presentModes = device.getSurfacePresentModesKHR(surface);
            if (formats.empty() || presentModes.empty()) return -1;

            int score = 1;

            switch (properties.deviceType)
            {
                case vk::PhysicalDeviceType::eDiscreteGpu:
                    score += 10000;
                    break;
                case vk::PhysicalDeviceType::eIntegratedGpu:
                    score += 1000;
                    break;
                case vk::PhysicalDeviceType::eVirtualGpu:
                    score += 500;
                    break;
                default:
                    score += 10;
                    break;
            }

            auto memProperties = device.getMemoryProperties();
            for (uint32_t i = 0; i < memProperties.memoryHeapCount; ++i)
            {
                if (memProperties.memoryHeaps[i].flags & vk::MemoryHeapFlagBits::eDeviceLocal)
                    score += static_cast<int>(memProperties.memoryHeaps[i].size / (1024 * 1024 * 16));
            }

            score += properties.limits.maxImageDimension2D / 1024;

            return score;
        }

        Device::Device() = default;

        Device::Device(Instance* instance, PhysicalDevice* physicalDevice, const Surface& surface)
        {
            (void)instance;

            if (!physicalDevice || !physicalDevice->GetDevice())
                throw std::runtime_error("Cannot create a device without a physical device");

            const vk::raii::SurfaceKHR& vkSurface = *surface.GetSurface();
            const vk::SurfaceKHR surfaceHandle = vkSurface;
            if (!surfaceHandle)
                throw std::runtime_error("Cannot create a device without a Vulkan surface");

            const std::vector<vk::QueueFamilyProperties> queueFamilyProperties =
                physicalDevice->GetQueueFamilyProperties();

            const auto invalidIndex = std::numeric_limits<uint32_t>::max();
            uint32_t graphicsIndex = invalidIndex;
            uint32_t presentIndex = invalidIndex;

            for (uint32_t i = 0; i < queueFamilyProperties.size(); ++i)
            {
                if (graphicsIndex == invalidIndex &&
                    (queueFamilyProperties[i].queueFlags & vk::QueueFlagBits::eGraphics) != static_cast<vk::QueueFlags>(0))
                {
                    graphicsIndex = i;
                }

                if (presentIndex == invalidIndex &&
                    physicalDevice->GetDevice()->getSurfaceSupportKHR(i, vkSurface))
                {
                    presentIndex = i;
                }
            }

            if (graphicsIndex == invalidIndex)
                throw std::runtime_error("No graphics queue family found!");
            if (presentIndex == invalidIndex)
                throw std::runtime_error("No present queue family found!");

            vk::StructureChain<
                vk::PhysicalDeviceFeatures2,
                vk::PhysicalDeviceVulkan11Features,
                vk::PhysicalDeviceVulkan13Features,
                vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT> featureChain;

            featureChain.get<vk::PhysicalDeviceFeatures2>().features.samplerAnisotropy = vk::True;
#ifdef SINGULARITY_ENABLE_DEBUG
            featureChain.get<vk::PhysicalDeviceFeatures2>().features.fillModeNonSolid = physicalDevice->GetDevice()->getFeatures().fillModeNonSolid;
#endif
            featureChain.get<vk::PhysicalDeviceVulkan11Features>().shaderDrawParameters = true;
            featureChain.get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering = true;
            featureChain.get<vk::PhysicalDeviceVulkan13Features>().synchronization2 = true;
            featureChain.get<vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>().extendedDynamicState = true;

            float queuePriority = 0.5f;
            std::vector<vk::DeviceQueueCreateInfo> queueCreateInfos;
            queueCreateInfos.reserve(2);

            auto addQueueCreateInfo = [&](uint32_t familyIndex)
            {
                vk::DeviceQueueCreateInfo queueCreateInfo;
                queueCreateInfo.queueFamilyIndex = familyIndex;
                queueCreateInfo.queueCount = 1;
                queueCreateInfo.pQueuePriorities = &queuePriority;
                queueCreateInfos.push_back(queueCreateInfo);
            };

            addQueueCreateInfo(graphicsIndex);
            if (presentIndex != graphicsIndex)
                addQueueCreateInfo(presentIndex);

            const auto& requiredExtensions = PhysicalDevice::GetRequiredExtensions();

            vk::DeviceCreateInfo deviceCreateInfo;
            deviceCreateInfo.pNext = &featureChain.get<vk::PhysicalDeviceFeatures2>();
            deviceCreateInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size());
            deviceCreateInfo.pQueueCreateInfos = queueCreateInfos.data();
            deviceCreateInfo.enabledExtensionCount = static_cast<uint32_t>(requiredExtensions.size());
            deviceCreateInfo.ppEnabledExtensionNames = requiredExtensions.data();

            m_device = vk::raii::Device(*physicalDevice->GetDevice(), deviceCreateInfo);
            volkLoadDevice(*m_device);
            m_graphicsQueue = vk::raii::Queue(m_device, graphicsIndex, 0);
            m_presentQueue = (presentIndex == graphicsIndex)
                ? m_graphicsQueue
                : vk::raii::Queue(m_device, presentIndex, 0);

            m_graphicsQueueFamilyIndex = graphicsIndex;
            m_presentQueueFamilyIndex = presentIndex;

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan local device and graphics queue for " + physicalDevice->GetDeviceName());
#endif
        }
    }
}