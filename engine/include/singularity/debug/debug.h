#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

#include <SDL3/SDL_events.h>

#include <singularitylib_export.h>

#include "singularity/core/result.h"

#ifdef SINGULARITY_ENABLE_VULKAN
#include <vulkan/vulkan.h>
#endif

namespace Singularity
{
    class RenderTarget;
    class RenderPipeline;
    class Window;

    class SINGULARITY_EXPORT Debug
    {
    public:
        using UiCallback = std::function<void(Debug&)>;

        struct TextureView
        {
            std::uint64_t id = 0;
            bool flipVertically = false;
        };

        Debug();
        ~Debug();

        Debug(const Debug&) = delete;
        Debug& operator=(const Debug&) = delete;
        Debug(Debug&&) = delete;
        Debug& operator=(Debug&&) = delete;

        [[nodiscard]] Result<void> Init(Window& window);
        void Shutdown();

        void SetUiCallback(UiCallback callback);
        void SetRenderTarget(RenderTarget* renderTarget);

        [[nodiscard]] RenderTarget* GetRenderTarget() const;
        [[nodiscard]] Window* GetWindow() const;
        [[nodiscard]] bool IsInitialized() const;

        void ProcessEvent(const SDL_Event& event);
        void Frame();
        void ShowDemoWindow();

        [[nodiscard]] std::optional<TextureView> GetTexture(RenderTarget& target);

#ifdef SINGULARITY_ENABLE_OPENGL
        void RenderOpenGL();
#endif

#ifdef SINGULARITY_ENABLE_VULKAN
        void RenderVulkan(VkCommandBuffer commandBuffer);
#endif

    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };
}