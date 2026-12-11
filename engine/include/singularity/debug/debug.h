#pragma once

#ifndef SINGULARITY_ENABLE_DEBUG
#error "Singularity debug UI is unavailable in this build configuration"
#endif

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <glm/glm.hpp>
#include <string_view>
#include <vector>

#include <SDL3/SDL_events.h>

#include <singularitylib_export.h>

#include "singularity/core/result.h"
#include "singularity/core/id.h"

#ifdef SINGULARITY_ENABLE_VULKAN
#include <vulkan/vulkan.h>
#endif

namespace Singularity
{
    class RenderTarget;
    class RenderPipeline;
    class Window;

    namespace Components
    {
        class Component;
    }

    namespace Scene
    {
        class Scene;
    }

    namespace Reflection
    {
        struct Property;
    }

    class SINGULARITY_EXPORT Debug
    {
    public:
        using UiCallback = std::function<void(Debug&)>;

        struct AssetOption
        {
            AssetId id = kInvalidAssetId;
            std::string name;
        };

        using AssetProvider = std::function<std::vector<AssetOption>(std::string_view assetType)>;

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
        void SetAssetProvider(AssetProvider provider);
        void SetRenderTarget(RenderTarget* renderTarget);

        void SetVisible(bool visible);
        void ToggleVisibility();
        [[nodiscard]] bool IsVisible() const;

        void SetToggleHotkey(SDL_Keycode hotkey, SDL_Keymod modifiers = SDL_KMOD_NONE);

        void SetLayoutPath(std::string path);
        [[nodiscard]] const std::string& GetLayoutPath() const;

        [[nodiscard]] RenderTarget* GetRenderTarget() const;
        [[nodiscard]] Window* GetWindow() const;
        [[nodiscard]] bool IsInitialized() const;

        void ProcessEvent(const SDL_Event& event);
        void Frame();
        void ShowDemoWindow();
        void Draw(Components::Component& component);
        bool DrawProperty(Components::Component& component, const Reflection::Property& property, const Components::Component* defaults = nullptr);
        void DrawSceneHierarchy(Scene::Scene& scene);
        void DrawLogger();
        void DrawPerformance();
        void DrawResourceBrowser();
        void SetWireframe(bool enabled);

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