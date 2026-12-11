#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>

#include "devices.h"
#include "shader.h"
#include "swapchain.h"
#include "../vertices.h"

namespace Singularity
{
    namespace Vulkan
    {
        class SINGULARITY_EXPORT GraphicsPipeline
        {
        public:
            GraphicsPipeline();
            explicit GraphicsPipeline(const Device* device,
                                      const SwapChain* swapChain,
                                      const Shader* shader,
                                      vk::DescriptorSetLayout descriptorSetLayout = nullptr,
                                      vk::Format depthFormat = vk::Format::eUndefined,
                                      bool transparent = false,
                                      vk::Format colorFormat = vk::Format::eUndefined,
                                      vk::PolygonMode polygonMode = vk::PolygonMode::eFill);
            ~GraphicsPipeline() = default;

            GraphicsPipeline(const GraphicsPipeline&) = delete;
            GraphicsPipeline& operator=(const GraphicsPipeline&) = delete;
            GraphicsPipeline(GraphicsPipeline&&) noexcept = default;
            GraphicsPipeline& operator=(GraphicsPipeline&&) noexcept = default;

            vk::raii::PipelineLayout* GetPipelineLayout() { return &m_pipelineLayout; }
            const vk::raii::PipelineLayout* GetPipelineLayout() const { return &m_pipelineLayout; }
            vk::raii::Pipeline* GetPipeline() { return &m_pipeline; }
            const vk::raii::Pipeline* GetPipeline() const { return &m_pipeline; }
            [[nodiscard]] bool IsValid() const noexcept { return static_cast<bool>(*m_pipeline); }
        private:
            vk::raii::PipelineLayout m_pipelineLayout = nullptr;
            vk::raii::Pipeline m_pipeline = nullptr;
        };
    }
}