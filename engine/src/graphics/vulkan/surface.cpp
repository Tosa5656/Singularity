#include "singularity/graphics/vulkan/surface.h"
#include "singularity/graphics/window.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <volk.h>

#include <stdexcept>
#include <string>

namespace Singularity
{
    namespace Vulkan
    {
        Surface::Surface() = default;

        Surface::Surface(Window* window, Instance* instance)
        {
            if (!window || !window->GetBackendHandle())
                throw std::runtime_error("Cannot create a Vulkan surface without a window");
            if (!instance || !instance->GetInstance() || !**instance->GetInstance())
                throw std::runtime_error("Cannot create a Vulkan surface without a Vulkan instance");

            const vk::raii::Instance& raiiInstance = *instance->GetInstance();
            VkInstance rawInstance = *raiiInstance;
            VkSurfaceKHR rawSurface = nullptr;

            if (!SDL_Vulkan_CreateSurface(
                    static_cast<SDL_Window*>(window->GetBackendHandle()),
                    rawInstance,
                    nullptr,
                    &rawSurface))
            {
                throw std::runtime_error(std::string("Failed to create Vulkan surface: ") + SDL_GetError());
            }

            try
            {
                m_surface = vk::raii::SurfaceKHR(raiiInstance, rawSurface);
            }
            catch (...)
            {
                vkDestroySurfaceKHR(rawInstance, rawSurface, nullptr);
                throw;
            }
        }
    }
}