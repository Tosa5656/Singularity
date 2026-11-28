#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan buffers require SINGULARITY_ENABLE_VULKAN"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>
#include "instance.h"
#include "surface.h"

#include <functional>
#include <limits>
#include <utility>
#include <vector>

namespace Singularity
{
    namespace Vulkan
    {
        class SINGULARITY_EXPORT PhysicalDevice
        {
        public:
            using PickFunction = std::function<vk::raii::PhysicalDevice(
                const std::vector<vk::raii::PhysicalDevice>&,
                const vk::raii::SurfaceKHR&)>;

            PhysicalDevice();
            explicit PhysicalDevice(Instance* instance, const vk::raii::SurfaceKHR& surface);
            ~PhysicalDevice() = default;

            PhysicalDevice(const PhysicalDevice&) = delete;
            PhysicalDevice& operator=(const PhysicalDevice&) = delete;
            PhysicalDevice(PhysicalDevice&&) noexcept = default;
            PhysicalDevice& operator=(PhysicalDevice&&) noexcept = default;

            void SetPickFunction(PickFunction function) { m_pickFunction = std::move(function); }

            const std::vector<vk::QueueFamilyProperties> GetQueueFamilyProperties() { return m_device.getQueueFamilyProperties(); }
            std::string GetDeviceName();

            vk::raii::PhysicalDevice* GetDevice() { return &m_device; }
            const vk::raii::PhysicalDevice* GetDevice() const { return &m_device; }
            static const std::vector<const char*>& GetRequiredExtensions() { return m_requiredExtensions; }
        private:
            static vk::raii::PhysicalDevice Pick(const std::vector<vk::raii::PhysicalDevice>& devices, const vk::raii::SurfaceKHR& surface);
            static int RateDevice(const vk::raii::PhysicalDevice& device, const vk::raii::SurfaceKHR& surface);

            vk::raii::PhysicalDevice m_device = nullptr;
            PickFunction m_pickFunction = &PhysicalDevice::Pick;

            inline static const std::vector<const char*> m_requiredExtensions = {
                vk::KHRSwapchainExtensionName
            };
        };

        class SINGULARITY_EXPORT Device
        {
        public:
            Device();
            explicit Device(Instance* instance, PhysicalDevice* physicalDevice, const Surface& surface);
            ~Device() = default;

            Device(const Device&) = delete;
            Device& operator=(const Device&) = delete;
            Device(Device&&) noexcept = default;
            Device& operator=(Device&&) noexcept = default;

            vk::raii::Device* GetDevice() { return &m_device; }
            const vk::raii::Device* GetDevice() const { return &m_device; }
            vk::raii::Queue* GetGraphicsQueue() { return &m_graphicsQueue; }
            vk::raii::Queue* GetPresentQueue() { return &m_presentQueue; }

            uint32_t GetGraphicsQueueFamilyIndex() const { return m_graphicsQueueFamilyIndex; }
            uint32_t GetPresentQueueFamilyIndex() const { return m_presentQueueFamilyIndex; }
        private:
            vk::raii::Device m_device = nullptr;
            vk::raii::Queue m_graphicsQueue = nullptr;
            vk::raii::Queue m_presentQueue = nullptr;

            uint32_t m_graphicsQueueFamilyIndex = std::numeric_limits<uint32_t>::max();
            uint32_t m_presentQueueFamilyIndex = std::numeric_limits<uint32_t>::max();
        };
    }
}