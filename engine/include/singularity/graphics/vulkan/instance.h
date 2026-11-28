#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include "singularity/singularity_info.h"
#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>

#include <cstdint>
#include <string>
#include <vector>
#include <format>

namespace Singularity
{
    namespace Vulkan
    {
        struct SINGULARITY_EXPORT InstanceProperties
        {
            std::string application_name;
            uint32_t application_version;
        };

        class SINGULARITY_EXPORT Instance
        {
        public:
            explicit Instance(const InstanceProperties& properties = InstanceProperties());
            ~Instance();

            Instance(const Instance&) = delete;
            Instance& operator=(const Instance&) = delete;
            Instance(Instance&&) = delete;
            Instance& operator=(Instance&&) = delete;

            std::vector<vk::raii::PhysicalDevice> EnumeratePhysicalDevices();

            vk::raii::Context* GetContext() { return &m_context; };
            vk::raii::Instance* GetInstance() { return &m_instance; };
            vk::raii::DebugUtilsMessengerEXT* GetDebugUtilsMessenger() { return &m_debugMessenger; };
        private:
            static VKAPI_ATTR vk::Bool32 VKAPI_CALL DebugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT severity, vk::DebugUtilsMessageTypeFlagsEXT type, const vk::DebugUtilsMessengerCallbackDataEXT *pCallbackData, void *);
            void SetupDebugMessenger();

            std::vector<const char*> GetRequiredInstanceExtensions();

            vk::raii::Context m_context;
            vk::raii::Instance m_instance = nullptr;
            vk::raii::DebugUtilsMessengerEXT m_debugMessenger = nullptr;

            InstanceProperties m_properties;

            const std::vector<char const*> m_validationLayers = {
                "VK_LAYER_KHRONOS_validation"
            };

#ifdef NDEBUG
            const bool m_enableValidationLayers = false;
#else
            const bool m_enableValidationLayers = true;
#endif
        };
    }
}