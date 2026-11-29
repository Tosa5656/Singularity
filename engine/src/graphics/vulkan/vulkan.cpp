#include "singularity/graphics/vulkan/vulkan.h"
#include "singularity/graphics/window.h"

#include <limits>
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
            m_allocator = Allocator(m_instance, &m_physicalDevice, &m_device);
            m_swapChain = SwapChain(window, &m_physicalDevice, m_device, m_surface);
            m_shader = Shader(&m_device, "shaders/vulkan/shader.spv");
            m_vertexBuffer = VertexBuffer(&m_allocator, &m_device, {
                {{-0.5f, -0.5f, 0.0f}, {1.0f, 0.0f, 0.0f}},
                {{0.5f, -0.5f, 0.0f}, {0.0f, 1.0f, 0.0f}},
                {{0.5f, 0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}},
                {{-0.5f, 0.5f, 0.0f}, {1.0f, 1.0f, 1.0f}}
            });
            m_indexBuffer = IndexBuffer(&m_allocator, &m_device, {
                0, 1, 2, 2, 3, 0
            });
            m_graphicsPipeline = GraphicsPipeline(&m_device, &m_swapChain, &m_shader);
            m_commandBuffer = CommandBuffer(&m_device, &m_swapChain, &m_graphicsPipeline, &m_vertexBuffer, &m_indexBuffer);
            m_syncObjects = SyncObjects(&m_device);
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

        void VulkanRenderPipeline::RefreshSwapChain()
        {
            if (m_device.GetDevice())
                m_device.GetDevice()->waitIdle();

            m_commandBuffer = CommandBuffer();
            m_graphicsPipeline = GraphicsPipeline();

            if (!m_swapChain.Recreate())
                return;

            m_graphicsPipeline = GraphicsPipeline(&m_device, &m_swapChain, &m_shader);
            m_commandBuffer = CommandBuffer(&m_device, &m_swapChain, &m_graphicsPipeline, &m_vertexBuffer, &m_indexBuffer);

            if (m_window)
                m_window->ConsumeFramebufferResize();
        }

        void VulkanRenderPipeline::Draw()
        {
            if (!m_device.GetDevice() || !m_swapChain.GetSwapChain() || !m_commandBuffer.GetCommandBuffer())
                return;

            if (m_window)
            {
                uint32_t width = 0;
                uint32_t height = 0;
                m_window->GetPixelSize(width, height);
                if (width == 0 || height == 0)
                    return;
            }

            vk::raii::Device* device = m_device.GetDevice();
            const uint64_t timeout = std::numeric_limits<uint64_t>::max();

            const vk::Result fenceResult = device->waitForFences(**m_syncObjects.GetFrameInFlightFence(), vk::True, timeout);
            if (fenceResult != vk::Result::eSuccess)
                throw std::runtime_error("Failed to wait for the previous frame!");

            auto [acquireResult, imageIndex] = m_swapChain.GetSwapChain()->acquireNextImage(
                timeout, **m_syncObjects.GetImageAvailableSemaphore(), nullptr);

            if (acquireResult == vk::Result::eErrorOutOfDateKHR)
            {
                RefreshSwapChain();
                return;
            }
            if (acquireResult == vk::Result::eTimeout || acquireResult == vk::Result::eNotReady)
                return;
            if (acquireResult != vk::Result::eSuccess && acquireResult != vk::Result::eSuboptimalKHR)
                throw std::runtime_error("Failed to acquire a swap chain image!");

            device->resetFences(**m_syncObjects.GetFrameInFlightFence());

            m_commandBuffer.Record(imageIndex);

            m_device.GetGraphicsQueue()->waitIdle();
            m_device.GetPresentQueue()->waitIdle();

            const vk::raii::CommandBuffer& commandBuffer = *m_commandBuffer.GetCommandBuffer();
            vk::PipelineStageFlags waitDestinationStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);

            vk::SubmitInfo submitInfo;
            submitInfo.waitSemaphoreCount = 1;
            submitInfo.pWaitSemaphores = &**m_syncObjects.GetImageAvailableSemaphore();
            submitInfo.pWaitDstStageMask = &waitDestinationStageMask;
            submitInfo.commandBufferCount = 1;
            submitInfo.pCommandBuffers = &*commandBuffer;
            submitInfo.signalSemaphoreCount = 1;
            submitInfo.pSignalSemaphores = &**m_syncObjects.GetRenderFinishedSemaphore();
            m_device.GetGraphicsQueue()->submit(submitInfo, **m_syncObjects.GetFrameInFlightFence());

            const vk::raii::SwapchainKHR& swapChain = *m_swapChain.GetSwapChain();
            vk::PresentInfoKHR presentInfo;
            presentInfo.waitSemaphoreCount = 1;
            presentInfo.pWaitSemaphores = &**m_syncObjects.GetRenderFinishedSemaphore();
            presentInfo.swapchainCount = 1;
            presentInfo.pSwapchains = &*swapChain;
            presentInfo.pImageIndices = &imageIndex;
            presentInfo.pResults = nullptr;

            const vk::Result presentResult = m_device.GetPresentQueue()->presentKHR(presentInfo);
            if (presentResult != vk::Result::eSuccess &&
                presentResult != vk::Result::eSuboptimalKHR &&
                presentResult != vk::Result::eErrorOutOfDateKHR)
                throw std::runtime_error("Failed to present a swap chain image!");

            if (presentResult == vk::Result::eSuboptimalKHR ||
                presentResult == vk::Result::eErrorOutOfDateKHR ||
                (m_window && m_window->HasPendingFramebufferResize()))
                RefreshSwapChain();
        }

        void VulkanRenderPipeline::Destroy()
        {
            if (m_device.GetDevice())
                m_device.GetDevice()->waitIdle();

            RenderPipeline::Destroy();
        }
    }
}