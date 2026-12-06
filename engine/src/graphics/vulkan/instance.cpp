#include "singularity/graphics/vulkan/instance.h"
#include "singularity/utils/logger.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <volk.h>

#include <stdexcept>
#include <string>
#include <vector>

namespace Singularity
{
    namespace Vulkan
    {
        Instance::Instance(const InstanceProperties& properties)
            : m_properties(properties)
        {
            vk::ApplicationInfo application_info = {};
            application_info.pApplicationName = properties.application_name.c_str();
            application_info.applicationVersion = properties.application_version;
            application_info.pEngineName = "Singularity Engine";
            application_info.engineVersion = VK_MAKE_VERSION(SINGULARITY_VERSION_MAJOR, SINGULARITY_VERSION_MINOR, SINGULARITY_VERSION_PATCH);
            application_info.apiVersion = vk::ApiVersion14;

            std::vector<char const *> requiredLayers;
            if (m_enableValidationLayers)
            {
                requiredLayers.assign(m_validationLayers.begin(), m_validationLayers.end());
            }

            auto layerProperties = m_context.enumerateInstanceLayerProperties();
            auto unsupportedLayerIt = std::ranges::find_if(requiredLayers,
                                                           [&layerProperties](auto const &requiredLayer) {
                                                               return std::ranges::none_of(layerProperties,
                                                                                           [requiredLayer](auto const &layerProperty) { return strcmp(layerProperty.layerName, requiredLayer) == 0; });
                                                           });
            if (unsupportedLayerIt != requiredLayers.end())
            {
                throw std::runtime_error("Required layer not supported: " + std::string(*unsupportedLayerIt));
            }

            auto requiredExtensions = GetRequiredInstanceExtensions();

            auto extensionProperties = m_context.enumerateInstanceExtensionProperties();
            auto unsupportedPropertyIt =
                std::ranges::find_if(requiredExtensions,
                                     [&extensionProperties](auto const &requiredExtension) {
                                         return std::ranges::none_of(extensionProperties,
                                                                     [requiredExtension](auto const &extensionProperty) { return strcmp(extensionProperty.extensionName, requiredExtension) == 0; });
                                     });
            if (unsupportedPropertyIt != requiredExtensions.end())
            {
                throw std::runtime_error("Required extension not supported: " + std::string(*unsupportedPropertyIt));
            }

            vk::InstanceCreateInfo instance_create_info = {};
            instance_create_info.pApplicationInfo = &application_info;
            instance_create_info.enabledLayerCount = static_cast<uint32_t>(requiredLayers.size()),
            instance_create_info.ppEnabledLayerNames = requiredLayers.data();
            instance_create_info.enabledExtensionCount = static_cast<uint32_t>(requiredExtensions.size());
            instance_create_info.ppEnabledExtensionNames = requiredExtensions.data();

            m_instance = vk::raii::Instance(m_context, instance_create_info);
            volkLoadInstance(*m_instance);

            SetupDebugMessenger();

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan instance for application \"" + properties.application_name + "\"");
#endif
        }

        std::vector<vk::raii::PhysicalDevice> Instance::EnumeratePhysicalDevices()
        {
            return m_instance.enumeratePhysicalDevices();
        }

        VKAPI_ATTR vk::Bool32 VKAPI_CALL Instance::DebugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT severity, vk::DebugUtilsMessageTypeFlagsEXT type, const vk::DebugUtilsMessengerCallbackDataEXT *pCallbackData, void *)
        {
            const char* severityStr = "UNKNOWN";

            switch (severity)
            {
                case vk::DebugUtilsMessageSeverityFlagBitsEXT::eVerbose:
                    severityStr = "VERBOSE";
                    break;
                case vk::DebugUtilsMessageSeverityFlagBitsEXT::eInfo:
                    severityStr = "INFO";
                    break;
                case vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning:
                    severityStr = "WARNING";
                    break;
                case vk::DebugUtilsMessageSeverityFlagBitsEXT::eError:
                    severityStr = "ERROR";
                    break;
            }

            std::string typeStr;
            if (type & vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral) typeStr += "General|";
            if (type & vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation) typeStr += "Validation|";
            if (type & vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance) typeStr += "Performance|";
            if (!typeStr.empty()) typeStr.pop_back();

            const char* msgIdName = pCallbackData->pMessageIdName ? pCallbackData->pMessageIdName : "NoID";

            std::string message = std::format("[Vulkan {}][{}] ({}):\n  {}",
                severityStr,
                typeStr,
                msgIdName,
                pCallbackData->pMessage);

            if (pCallbackData->objectCount > 0 && pCallbackData->pObjects != nullptr)
            {
                message += "\n  Objects involved:";
                for (uint32_t i = 0; i < pCallbackData->objectCount; ++i)
                {
                    const auto& obj = pCallbackData->pObjects[i];
                    const char* objName = obj.pObjectName ? obj.pObjectName : "Unnamed";
                    message += std::format("\n    - [{}] Handle: 0x{:x}, Name: {}",
                        vk::to_string(obj.objectType),
                        obj.objectHandle,
                        objName);
                }
            }

            if (severity >= vk::DebugUtilsMessageSeverityFlagBitsEXT::eError)
                Utils::Logger::LogError("Vulkan", message, Utils::LoggerErrorType::NonCritical);
            else if (severity >= vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning)
                Utils::Logger::LogWarning("Vulkan", message);
            else
                Utils::Logger::LogInfo("Vulkan", message);

            return vk::False;
        }

        void Instance::SetupDebugMessenger()
        {
            if (!m_enableValidationLayers)
                return;

            vk::DebugUtilsMessageSeverityFlagsEXT severityFlags(vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
                                                            vk::DebugUtilsMessageSeverityFlagBitsEXT::eError);
            vk::DebugUtilsMessageTypeFlagsEXT messageTypeFlags(vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral | vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance | vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation);

            vk::DebugUtilsMessengerCreateInfoEXT debugUtilsMessengerCreateInfoEXT;
            debugUtilsMessengerCreateInfoEXT.messageSeverity = severityFlags;
            debugUtilsMessengerCreateInfoEXT.messageType = messageTypeFlags;
            debugUtilsMessengerCreateInfoEXT.pfnUserCallback = &DebugCallback;

            m_debugMessenger = m_instance.createDebugUtilsMessengerEXT(debugUtilsMessengerCreateInfoEXT);
        }

        std::vector<const char*> Instance::GetRequiredInstanceExtensions()
        {
            uint32_t sdlExtensionCount = 0;
            const char* const* sdlExtensions = SDL_Vulkan_GetInstanceExtensions(&sdlExtensionCount);
            if (!sdlExtensions || sdlExtensionCount == 0)
                throw std::runtime_error(std::string("Failed to get Vulkan instance extensions: ") + SDL_GetError());

            std::vector<const char*> extensions(sdlExtensions, sdlExtensions + sdlExtensionCount);

            if (m_enableValidationLayers)
                extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

            return extensions;
        }

        Instance::~Instance() = default;
    }
}