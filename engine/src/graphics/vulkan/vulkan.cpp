#include "singularity/graphics/vulkan/vulkan.h"
#include "singularity/graphics/window.h"

#include <stdexcept>

namespace Singularity
{
    namespace Vulkan
    {
        VulkanRenderPipeline::VulkanRenderPipeline() = default;

        VulkanRenderPipeline::~VulkanRenderPipeline() = default;

        void VulkanRenderPipeline::Init(ApplicationProperties* application_properties, Window* window)
        {
            RenderPipeline::Init(application_properties, window);

            if (!m_instance)
                throw std::runtime_error("VulkanRenderPipeline has no Vulkan instance; create it in Application first");
            if (!window)
                throw std::runtime_error("VulkanRenderPipeline requires a window to create a surface");

            m_surface = Surface(window, m_instance);
            m_physicalDevice = PhysicalDevice(m_instance, *m_surface.GetSurface());
            m_device = Device(m_instance, &m_physicalDevice, m_surface);
            m_swapChain = SwapChain(window, &m_physicalDevice, m_device, m_surface);
            m_shader = Shader(&m_device, "shaders/shader.spv");
            m_graphicsPipeline = GraphicsPipeline(&m_device, &m_swapChain, &m_shader);
        }

        void VulkanRenderPipeline::LoadLibrary()
        {
            static bool loaded = false;
            if (loaded)
                return;

            if (!SDL_Vulkan_LoadLibrary(nullptr))
                throw std::runtime_error(std::string("Failed to load Vulkan library: ") + SDL_GetError());

            auto vkGetInstanceProcAddr =
                reinterpret_cast<PFN_vkGetInstanceProcAddr>(SDL_Vulkan_GetVkGetInstanceProcAddr());
            if (!vkGetInstanceProcAddr)
                throw std::runtime_error(std::string("Failed to get vkGetInstanceProcAddr: ") + SDL_GetError());

            volkInitializeCustom(vkGetInstanceProcAddr);
            loaded = true;
        }

        std::unique_ptr<Instance> VulkanRenderPipeline::CreateInstance(const ApplicationProperties& application_properties)
        {
            InstanceProperties instance_properties;
            instance_properties.application_name = application_properties.title;
            instance_properties.application_version = VK_MAKE_VERSION(
                application_properties.version.major,
                application_properties.version.minor,
                application_properties.version.patch
            );

            return std::make_unique<Instance>(instance_properties);
        }

        void VulkanRenderPipeline::Draw()
        {
        }

        void VulkanRenderPipeline::Destroy()
        {
            RenderPipeline::Destroy();
        }
    }
}