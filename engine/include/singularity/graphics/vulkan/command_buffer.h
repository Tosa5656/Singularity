#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>

#include "devices.h"
#include "swapchain.h"
#include "graphics_pipeline.h"
#include "../vertices.h"
#include "indices.h"

#include <cstdint>

namespace Singularity
{
    namespace Vulkan
    {
        class SINGULARITY_EXPORT CommandBuffer
        {
        public:
            CommandBuffer();
            explicit CommandBuffer(const Device* device,
                                   const SwapChain* swapChain,
                                   const GraphicsPipeline* pipeline,
                                   const VertexBuffer* vertexBuffer,
                                   const IndexBuffer* indexBuffer);
            ~CommandBuffer() = default;

            CommandBuffer(const CommandBuffer&) = delete;
            CommandBuffer& operator=(const CommandBuffer&) = delete;
            CommandBuffer(CommandBuffer&&) noexcept = default;
            CommandBuffer& operator=(CommandBuffer&&) noexcept = default;

            vk::raii::CommandPool* GetCommandPool() { return &m_commandPool; }
            const vk::raii::CommandPool* GetCommandPool() const { return &m_commandPool; }
            vk::raii::CommandBuffer* GetCommandBuffer() { return &m_commandBuffer; }
            const vk::raii::CommandBuffer* GetCommandBuffer() const { return &m_commandBuffer; }

            void Record(uint32_t imageIndex);
        private:
            void TransitionImageLayout(uint32_t imageIndex,
                                       vk::ImageLayout oldLayout,
                                       vk::ImageLayout newLayout,
                                       vk::AccessFlags2 srcAccessMask,
                                       vk::AccessFlags2 dstAccessMask,
                                       vk::PipelineStageFlags2 srcStageMask,
                                       vk::PipelineStageFlags2 dstStageMask);

            vk::raii::CommandPool m_commandPool = nullptr;
            vk::raii::CommandBuffer m_commandBuffer = nullptr;

            const Device* m_device = nullptr;
            const SwapChain* m_swapChain = nullptr;
            const GraphicsPipeline* m_pipeline = nullptr;
            const VertexBuffer* m_vertexBuffer = nullptr;
            const IndexBuffer* m_indexBuffer = nullptr;
        };
    }
}