#include "singularity/graphics/vulkan/vulkan.h"
#include "singularity/graphics/window.h"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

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
            const vk::Format depthFormat = DepthBuffer::FindDepthFormat(*m_physicalDevice.GetDevice());
            m_depthBuffers.reserve(MaxFramesInFlight);
            for (uint32_t index = 0; index < MaxFramesInFlight; ++index)
                m_depthBuffers.emplace_back(
                    &m_allocator, &m_device, m_swapChain.GetExtent(), depthFormat);
            m_shader = Shader(&m_device, "shaders/vulkan/shader.spv");
            m_vertexBuffer = VertexBuffer(&m_allocator, &m_device, {
                {{-0.5f, -0.5f,  0.5f}, {0.95f, 0.55f, 0.55f}, {0.0f, 0.0f}, { 0.0f,  0.0f,  1.0f}},
                {{ 0.5f, -0.5f,  0.5f}, {0.95f, 0.55f, 0.55f}, {1.0f, 0.0f}, { 0.0f,  0.0f,  1.0f}},
                {{ 0.5f,  0.5f,  0.5f}, {0.95f, 0.55f, 0.55f}, {1.0f, 1.0f}, { 0.0f,  0.0f,  1.0f}},
                {{-0.5f,  0.5f,  0.5f}, {0.95f, 0.55f, 0.55f}, {0.0f, 1.0f}, { 0.0f,  0.0f,  1.0f}},
                {{ 0.5f, -0.5f, -0.5f}, {0.55f, 0.55f, 0.95f}, {0.0f, 0.0f}, { 0.0f,  0.0f, -1.0f}},
                {{-0.5f, -0.5f, -0.5f}, {0.55f, 0.55f, 0.95f}, {1.0f, 0.0f}, { 0.0f,  0.0f, -1.0f}},
                {{-0.5f,  0.5f, -0.5f}, {0.55f, 0.55f, 0.95f}, {1.0f, 1.0f}, { 0.0f,  0.0f, -1.0f}},
                {{ 0.5f,  0.5f, -0.5f}, {0.55f, 0.55f, 0.95f}, {0.0f, 1.0f}, { 0.0f,  0.0f, -1.0f}},
                {{ 0.5f, -0.5f,  0.5f}, {0.55f, 0.95f, 0.55f}, {0.0f, 0.0f}, { 1.0f,  0.0f,  0.0f}},
                {{ 0.5f, -0.5f, -0.5f}, {0.55f, 0.95f, 0.55f}, {1.0f, 0.0f}, { 1.0f,  0.0f,  0.0f}},
                {{ 0.5f,  0.5f, -0.5f}, {0.55f, 0.95f, 0.55f}, {1.0f, 1.0f}, { 1.0f,  0.0f,  0.0f}},
                {{ 0.5f,  0.5f,  0.5f}, {0.55f, 0.95f, 0.55f}, {0.0f, 1.0f}, { 1.0f,  0.0f,  0.0f}},
                {{-0.5f, -0.5f, -0.5f}, {0.95f, 0.95f, 0.55f}, {0.0f, 0.0f}, {-1.0f,  0.0f,  0.0f}},
                {{-0.5f, -0.5f,  0.5f}, {0.95f, 0.95f, 0.55f}, {1.0f, 0.0f}, {-1.0f,  0.0f,  0.0f}},
                {{-0.5f,  0.5f,  0.5f}, {0.95f, 0.95f, 0.55f}, {1.0f, 1.0f}, {-1.0f,  0.0f,  0.0f}},
                {{-0.5f,  0.5f, -0.5f}, {0.95f, 0.95f, 0.55f}, {0.0f, 1.0f}, {-1.0f,  0.0f,  0.0f}},
                {{-0.5f,  0.5f,  0.5f}, {0.85f, 0.85f, 0.85f}, {0.0f, 0.0f}, { 0.0f,  1.0f,  0.0f}},
                {{ 0.5f,  0.5f,  0.5f}, {0.85f, 0.85f, 0.85f}, {1.0f, 0.0f}, { 0.0f,  1.0f,  0.0f}},
                {{ 0.5f,  0.5f, -0.5f}, {0.85f, 0.85f, 0.85f}, {1.0f, 1.0f}, { 0.0f,  1.0f,  0.0f}},
                {{-0.5f,  0.5f, -0.5f}, {0.85f, 0.85f, 0.85f}, {0.0f, 1.0f}, { 0.0f,  1.0f,  0.0f}},
                {{-0.5f, -0.5f, -0.5f}, {0.55f, 0.85f, 0.95f}, {0.0f, 0.0f}, { 0.0f, -1.0f,  0.0f}},
                {{ 0.5f, -0.5f, -0.5f}, {0.55f, 0.85f, 0.95f}, {1.0f, 0.0f}, { 0.0f, -1.0f,  0.0f}},
                {{ 0.5f, -0.5f,  0.5f}, {0.55f, 0.85f, 0.95f}, {1.0f, 1.0f}, { 0.0f, -1.0f,  0.0f}},
                {{-0.5f, -0.5f,  0.5f}, {0.55f, 0.85f, 0.95f}, {0.0f, 1.0f}, { 0.0f, -1.0f,  0.0f}},
            });
            m_indexBuffer = IndexBuffer(&m_allocator, &m_device, {
                0,  1,  2,  2,  3,  0,
                4,  5,  6,  6,  7,  4,
                8,  9, 10, 10, 11,  8,
                12, 13, 14, 14, 15, 12,
                16, 17, 18, 18, 19, 16,
                20, 21, 22, 22, 23, 20
            });

            m_uniformDescriptorSetLayout = UniformDescriptorSetLayout(&m_device, {
                UniformDescriptorSetLayout::DefaultUniformBinding(),
                UniformDescriptorSetLayout::DefaultTextureBinding(1)
            });
            m_uniformBuffer = UniformBuffer(UniformBufferCreateInfo{
                &m_allocator,
                &m_device,
                sizeof(UniformBufferObject),
                vk::BufferUsageFlagBits::eUniformBuffer,
                MaxFramesInFlight
            });
            m_texture = Texture(&m_allocator, &m_device, "assets/texture.png");
            m_sampler = Sampler(&m_device, Singularity::SamplerCreateInfo{
                TextureFilter::eLinear,
                TextureFilter::eLinear,
                TextureMipmapMode::eLinear,
                TextureWrap::eRepeat,
                TextureWrap::eRepeat,
                TextureWrap::eRepeat,
                0.0f,
                1000.0f,
                16.0f,
                TextureCompareOp::eNone
            });
            m_uniformDescriptorSet = UniformDescriptorSet(
                &m_device, &m_uniformDescriptorSetLayout, MaxFramesInFlight);
            m_uniformDescriptorSet.BindBuffer(
                0, &m_uniformBuffer, 0, 0, sizeof(UniformBufferObject));
            m_uniformDescriptorSet.BindTexture(1, &m_texture, &m_sampler);

            m_graphicsPipeline = GraphicsPipeline(
                &m_device,
                &m_swapChain,
                &m_shader,
                **m_uniformDescriptorSetLayout.GetDescriptorSetLayout(),
                depthFormat);
            m_commandBuffers = CommandBuffer(
                &m_device,
                &m_swapChain,
                &m_graphicsPipeline,
                &m_vertexBuffer,
                &m_indexBuffer,
                &m_uniformDescriptorSet,
                &m_depthBuffers,
                MaxFramesInFlight);
            m_syncObjects = SyncObjects(&m_device, m_swapChain.GetImageCount());
            m_currentFrame = 0;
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

            m_commandBuffers = CommandBuffer();
            m_graphicsPipeline = GraphicsPipeline();

            if (!m_swapChain.Recreate())
                return;

            m_depthBuffers.clear();
            const vk::Format depthFormat = DepthBuffer::FindDepthFormat(*m_physicalDevice.GetDevice());
            m_depthBuffers.reserve(MaxFramesInFlight);
            for (uint32_t index = 0; index < MaxFramesInFlight; ++index)
                m_depthBuffers.emplace_back(
                    &m_allocator, &m_device, m_swapChain.GetExtent(), depthFormat);

            m_graphicsPipeline = GraphicsPipeline(
                &m_device,
                &m_swapChain,
                &m_shader,
                **m_uniformDescriptorSetLayout.GetDescriptorSetLayout(),
                depthFormat);
            m_commandBuffers = CommandBuffer(
                &m_device,
                &m_swapChain,
                &m_graphicsPipeline,
                &m_vertexBuffer,
                &m_indexBuffer,
                &m_uniformDescriptorSet,
                &m_depthBuffers,
                MaxFramesInFlight);
            m_syncObjects.ResizeImages(m_swapChain.GetImageCount());

            if (m_window)
                m_window->ConsumeFramebufferResize();
        }

        void VulkanRenderPipeline::UpdateUniformBuffer(uint32_t frameIndex)
        {
            static const auto startTime = std::chrono::high_resolution_clock::now();
            const auto currentTime = std::chrono::high_resolution_clock::now();
            const float time = std::chrono::duration<float>(currentTime - startTime).count();

            const vk::Extent2D extent = m_swapChain.GetExtent();
            if (extent.width == 0 || extent.height == 0)
                return;

            const glm::mat4 model = glm::rotate(
                glm::rotate(
                    glm::mat4(1.0f),
                    time * glm::radians(35.0f),
                    glm::vec3(1.0f, 0.0f, 0.0f)),
                time * glm::radians(50.0f),
                glm::vec3(0.0f, 1.0f, 0.0f));
            const glm::mat4 view = glm::lookAt(
                glm::vec3(2.0f, 2.0f, 2.0f),
                glm::vec3(0.0f, 0.0f, 0.0f),
                glm::vec3(0.0f, 0.0f, 1.0f));
            const glm::mat4 projection = glm::perspective(
                glm::radians(45.0f),
                static_cast<float>(extent.width) / static_cast<float>(extent.height),
                0.1f,
                10.0f);

            UniformBufferObject ubo{};
            ubo.model = model;
            ubo.view = view;
            ubo.projection = projection;
            ubo.normalMatrix = glm::transpose(glm::inverse(ubo.model));
            ubo.lightColor = glm::vec3(1.0f, 1.0f, 1.0f);
            ubo.lightPosition = glm::vec3(0.0f, 0.0f, 3.0f);
            ubo.viewPosition = glm::vec3(glm::inverse(view)[3]);
            m_uniformBuffer.Update(frameIndex, ubo);
        }

        void VulkanRenderPipeline::Draw()
        {
            if (!m_device.GetDevice() || !m_swapChain.GetSwapChain() || m_commandBuffers.GetFrameCount() == 0)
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
            const uint32_t frameIndex = m_currentFrame;

            const vk::Result fenceResult = device->waitForFences(
                **m_syncObjects.GetInFlightFence(frameIndex), vk::True, timeout);
            if (fenceResult != vk::Result::eSuccess)
                throw std::runtime_error("Failed to wait for the previous frame!");

            auto [acquireResult, imageIndex] = m_swapChain.GetSwapChain()->acquireNextImage(
                timeout, **m_syncObjects.GetImageAvailableSemaphore(frameIndex), nullptr);

            if (acquireResult == vk::Result::eErrorOutOfDateKHR)
            {
                RefreshSwapChain();
                return;
            }
            if (acquireResult == vk::Result::eTimeout || acquireResult == vk::Result::eNotReady)
                return;
            if (acquireResult != vk::Result::eSuccess && acquireResult != vk::Result::eSuboptimalKHR)
                throw std::runtime_error("Failed to acquire a swap chain image!");

            const vk::Fence imageFence = m_syncObjects.GetImageInFlight(imageIndex);
            if (imageFence)
            {
                const vk::Result imageFenceResult = device->waitForFences(imageFence, vk::True, timeout);
                if (imageFenceResult != vk::Result::eSuccess)
                    throw std::runtime_error("Failed to wait for the swap chain image to become free!");
            }
            m_syncObjects.SetImageInFlight(imageIndex, **m_syncObjects.GetInFlightFence(frameIndex));

            device->resetFences(**m_syncObjects.GetInFlightFence(frameIndex));

            UpdateUniformBuffer(frameIndex);
            m_commandBuffers.Record(imageIndex, frameIndex);

            const vk::raii::CommandBuffer& commandBuffer = *m_commandBuffers.GetCommandBuffer(frameIndex);
            vk::PipelineStageFlags waitDestinationStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);

            vk::SubmitInfo submitInfo;
            submitInfo.waitSemaphoreCount = 1;
            submitInfo.pWaitSemaphores = &**m_syncObjects.GetImageAvailableSemaphore(frameIndex);
            submitInfo.pWaitDstStageMask = &waitDestinationStageMask;
            submitInfo.commandBufferCount = 1;
            submitInfo.pCommandBuffers = &*commandBuffer;
            submitInfo.signalSemaphoreCount = 1;
            submitInfo.pSignalSemaphores = &**m_syncObjects.GetRenderFinishedSemaphore(imageIndex);
            m_device.GetGraphicsQueue()->submit(submitInfo, **m_syncObjects.GetInFlightFence(frameIndex));

            const vk::raii::SwapchainKHR& swapChain = *m_swapChain.GetSwapChain();
            vk::PresentInfoKHR presentInfo;
            presentInfo.waitSemaphoreCount = 1;
            presentInfo.pWaitSemaphores = &**m_syncObjects.GetRenderFinishedSemaphore(imageIndex);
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

            m_currentFrame = (m_currentFrame + 1) % MaxFramesInFlight;
        }

        void VulkanRenderPipeline::Destroy()
        {
            if (m_device.GetDevice())
                m_device.GetDevice()->waitIdle();

            m_uniformDescriptorSet = UniformDescriptorSet();
            m_texture = Texture();
            m_sampler = Sampler();
            m_depthBuffers.clear();

            RenderPipeline::Destroy();
        }
    }
}
