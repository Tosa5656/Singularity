#include "singularity/graphics/vulkan/instance.h"

#include <iostream>
#include <ostream>
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <volk.h>

#include <stdexcept>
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

            uint32_t sdlExtensionCount = 0;
            const char* const* sdlExtensions = SDL_Vulkan_GetInstanceExtensions(&sdlExtensionCount);
            if (!sdlExtensions || sdlExtensionCount == 0)
                throw std::runtime_error(std::string("Failed to get Vulkan instance extensions: ") + SDL_GetError());

            std::vector<const char*> extensions(sdlExtensions, sdlExtensions + sdlExtensionCount);

            vk::InstanceCreateInfo instance_create_info = {};
            instance_create_info.pApplicationInfo = &application_info;
            instance_create_info.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
            instance_create_info.ppEnabledExtensionNames = extensions.data();

            m_instance = vk::raii::Instance(m_context, instance_create_info);
            volkLoadInstance(*m_instance);

#ifndef NDEBUG
            std::cout << "Created Vulkan instance for application " << properties.application_name << std::endl;
#endif
        }

        Instance::~Instance() = default;

        Instance::Instance(Instance&&) noexcept = default;
        Instance& Instance::operator=(Instance&&) noexcept = default;
    }
}