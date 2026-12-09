#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>

#include "devices.h"
#include "swapchain.h"
#include "depth_buffer.h"
#include "graphics_pipeline.h"
#include "sync.h"
#include "../vertices.h"
#include "indices.h"

#include <cstdint>
#include <functional>
#include <vector>

namespace Singularity
{
    namespace Vulkan
    {
        class UniformDescriptorSet;

        using OverlayCallback = std::function<void(vk::CommandBuffer)>;

        struct SINGULARITY_EXPORT MeshDrawCommand
        {
            const VertexBuffer* vertexBuffer = nullptr;
            const IndexBuffer* indexBuffer = nullptr;
            const UniformDescriptorSet* descriptorSet = nullptr;
            const GraphicsPipeline* pipeline = nullptr;
            uint32_t dynamicOffset = 0;
            bool transparent = false;
        };

        struct SINGULARITY_EXPORT OffscreenTargetInfo
        {
            vk::Image colorImage = nullptr;
            vk::ImageView colorView = nullptr;
            vk::Image depthImage = nullptr;
            vk::ImageView depthView = nullptr;
            vk::Extent2D extent{};
            vk::ImageLayout colorLayout = vk::ImageLayout::eUndefined;
            const GraphicsPipeline* opaquePipeline = nullptr;
            const GraphicsPipeline* transparentPipeline = nullptr;
        };

        class SINGULARITY_EXPORT CommandBuffer
        {
        public:
            CommandBuffer();
            explicit CommandBuffer(const Device* device,
                                   const SwapChain* swapChain,
                                   const GraphicsPipeline* pipeline,
                                   const std::vector<DepthBuffer>* depthBuffers,
                                   uint32_t frameCount = MaxFramesInFlight,
                                   const GraphicsPipeline* transparentPipeline = nullptr);
            ~CommandBuffer() = default;

            CommandBuffer(const CommandBuffer&) = delete;
            CommandBuffer& operator=(const CommandBuffer&) = delete;
            CommandBuffer(CommandBuffer&&) noexcept = default;
            CommandBuffer& operator=(CommandBuffer&&) noexcept = default;

            [[nodiscard]] vk::raii::CommandPool* GetCommandPool() { return &m_commandPool; }
            [[nodiscard]] const vk::raii::CommandPool* GetCommandPool() const { return &m_commandPool; }
            [[nodiscard]] vk::raii::CommandBuffer* GetCommandBuffer(uint32_t frameIndex = 0)
            {
                return &m_commandBuffers.at(frameIndex);
            }
            [[nodiscard]] const vk::raii::CommandBuffer* GetCommandBuffer(uint32_t frameIndex = 0) const
            {
                return &m_commandBuffers.at(frameIndex);
            }
            [[nodiscard]] uint32_t GetFrameCount() const noexcept
            {
                return static_cast<uint32_t>(m_commandBuffers.size());
            }

            void Record(uint32_t imageIndex,
                        uint32_t frameIndex,
                        const std::vector<MeshDrawCommand>& draws,
                        const OffscreenTargetInfo* offscreen = nullptr,
                        const OverlayCallback& overlay = {});
        private:

            void RecordSwapChain(vk::raii::CommandBuffer& commandBuffer,
                                 uint32_t imageIndex,
                                 uint32_t frameIndex,
                                 const DepthBuffer& depthBuffer,
                                 const std::vector<MeshDrawCommand>& draws,
                                 const OverlayCallback& overlay);
            void RecordOffscreen(vk::raii::CommandBuffer& commandBuffer,
                                 uint32_t imageIndex,
                                 uint32_t frameIndex,
                                 const OffscreenTargetInfo& target,
                                 const std::vector<MeshDrawCommand>& draws,
                                 const OverlayCallback& overlay);
            void RecordOverlay(vk::raii::CommandBuffer& commandBuffer,
                               uint32_t imageIndex,
                               const OverlayCallback& overlay,
                               bool fromTransfer);
            void RecordDraws(vk::raii::CommandBuffer& commandBuffer,
                             uint32_t frameIndex,
                             const std::vector<MeshDrawCommand>& draws,
                             const GraphicsPipeline* opaquePipeline,
                             const GraphicsPipeline* transparentPipeline);
            void TransitionImageLayout(vk::raii::CommandBuffer& commandBuffer,
                                       vk::Image image,
                                       const vk::ImageSubresourceRange& subresourceRange,
                                       vk::ImageLayout oldLayout,
                                       vk::ImageLayout newLayout,
                                       vk::AccessFlags2 srcAccessMask,
                                       vk::AccessFlags2 dstAccessMask,
                                       vk::PipelineStageFlags2 srcStageMask,
                                       vk::PipelineStageFlags2 dstStageMask);

            void TransitionImageLayout(vk::raii::CommandBuffer& commandBuffer,
                                       uint32_t imageIndex,
                                       vk::ImageLayout oldLayout,
                                       vk::ImageLayout newLayout,
                                       vk::AccessFlags2 srcAccessMask,
                                       vk::AccessFlags2 dstAccessMask,
                                       vk::PipelineStageFlags2 srcStageMask,
                                       vk::PipelineStageFlags2 dstStageMask);
            void TransitionDepthImageLayout(vk::raii::CommandBuffer& commandBuffer,
                                            const DepthBuffer& depthBuffer,
                                            vk::ImageLayout oldLayout,
                                            vk::ImageLayout newLayout,
                                            vk::AccessFlags2 srcAccessMask,
                                            vk::AccessFlags2 dstAccessMask,
                                            vk::PipelineStageFlags2 srcStageMask,
                                            vk::PipelineStageFlags2 dstStageMask);

            vk::raii::CommandPool m_commandPool = nullptr;
            std::vector<vk::raii::CommandBuffer> m_commandBuffers;

            const Device* m_device = nullptr;
            const SwapChain* m_swapChain = nullptr;
            const GraphicsPipeline* m_pipeline = nullptr;
            const GraphicsPipeline* m_transparentPipeline = nullptr;
            const std::vector<DepthBuffer>* m_depthBuffers = nullptr;
        };
    }
}