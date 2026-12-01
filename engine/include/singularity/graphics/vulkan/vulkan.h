#pragma once
#include "shader.h"

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <memory>
#include <vector>

#include <volk.h>

#include "../render.h"
#include "instance.h"
#include "surface.h"
#include "devices.h"
#include "swapchain.h"
#include "depth_buffer.h"
#include "graphics_pipeline.h"
#include "buffer.h"
#include "command_buffer.h"
#include "../vertices.h"
#include "indices.h"
#include "../uniforms.h"
#include "uniforms.h"
#include "texture.h"
#include "sync.h"
#include <singularitylib_export.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <vulkan/vulkan_raii.hpp>
#include <iostream>

namespace Singularity
{
    struct ApplicationProperties;
    namespace Vulkan
    {
        class SINGULARITY_EXPORT VulkanRenderPipeline : public Singularity::RenderPipeline
        {
        public:
            VulkanRenderPipeline();
            ~VulkanRenderPipeline();

            static void LoadLibrary();
            static std::unique_ptr<Instance> CreateInstance(const ApplicationProperties& application_properties);

            void SetInstance(Instance* instance) { m_instance = instance; }
            Instance* GetInstance() const { return m_instance; }

            void Init(ApplicationProperties* application_properties, Window* window) override;
            void Draw() override;
            void Destroy() override;
        private:
            void RefreshSwapChain();
            void UpdateUniformBuffer(uint32_t frameIndex = 0);

            Instance* m_instance = nullptr;
            Surface m_surface;
            PhysicalDevice m_physicalDevice;
            Device m_device;
            Allocator m_allocator;
            UniformDescriptorSetLayout m_uniformDescriptorSetLayout;
            SwapChain m_swapChain;
            std::vector<DepthBuffer> m_depthBuffers;
            Shader m_shader;
            VertexBuffer m_vertexBuffer;
            IndexBuffer m_indexBuffer;
            UniformBuffer m_uniformBuffer;
            Texture m_texture;
            Sampler m_sampler;
            UniformDescriptorSet m_uniformDescriptorSet;
            GraphicsPipeline m_graphicsPipeline;
            CommandBuffer m_commandBuffers;
            SyncObjects m_syncObjects;
            uint32_t m_currentFrame = 0;
        };
    }
}