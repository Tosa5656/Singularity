#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include "../render.h"
#include <singularitylib_export.h>
#include <vulkan/vulkan_raii.hpp>
#include <iostream>

namespace Singularity
{
    namespace Vulkan
    {
        class SINGULARITY_EXPORT VulkanRenderPipeline : public Singularity::RenderPipeline
        {
        public:
            VulkanRenderPipeline();
            ~VulkanRenderPipeline();

            void Init(Window* window) override;
            void Draw() override;
            void Destroy() override;
        };
    }
}