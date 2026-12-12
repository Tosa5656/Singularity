#pragma once

#include <string>
#include <functional>
#include <memory>

#include "render.h"
#include "../utils/input.h"
#ifdef SINGULARITY_ENABLE_OPENGL
#include "opengl/opengl.h"
#endif
#ifdef SINGULARITY_ENABLE_VULKAN
#include "vulkan/vulkan.h"
#endif
#include <singularitylib_export.h>

#include "SDL3/SDL_events.h"
#include "singularity/utils/logger.h"
#include "singularity/core/result.h"
#include "../core/sdl_video_lifetime.h"
#include "../core/window_event_utils.h"

namespace Singularity
{
    enum class GraphicsAPI
    {
        None,
        Vulkan,
        OpenGL
    };

    struct ApplicationProperties;

    struct SINGULARITY_EXPORT WindowProperties
    {
        std::string title = "Singularity Engine";
        uint32_t width = 1280;
        uint32_t height = 720;
        GraphicsAPI api = GraphicsAPI::None;
        bool resizable = true;
        bool high_dpi = true;
        bool vsync = false;
    };

    struct SINGULARITY_EXPORT NativeWindowHandle
    {
        void* WindowHandle = nullptr;
        void* DisplayHandle = nullptr;
    };

    class SdlVideoLifetime;
#ifdef SINGULARITY_ENABLE_DEBUG
    class Debug;
#endif

    namespace Audio
    {
        class AudioDevice;
        class AudioContext;
    }

    class SINGULARITY_EXPORT Window
    {
    public:
        using EventCallbackFunction = std::function<void(void* rawSDLEvent)>;

        explicit Window(const WindowProperties& props = WindowProperties(),
                        ApplicationProperties* applicationProperties = nullptr,
                        void* backendContext = nullptr);
        ~Window();

        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;
        Window(Window&&) noexcept;
        Window& operator=(Window&&) noexcept;

        void HandleEvent(SDL_Event* event);
        void UpdateInput();
        void Render();

        [[nodiscard]] uint32_t GetWidth() const;
        [[nodiscard]] uint32_t GetHeight() const;
        void GetPixelSize(uint32_t& outWidth, uint32_t& outHeight) const;
        [[nodiscard]] GraphicsAPI GetGraphicsAPI() const;
        [[nodiscard]] std::string GetTitle() const;

        [[nodiscard]] bool ShouldClose() const { return m_shouldClose; }
        [[nodiscard]] bool IsMinimized() const { return m_minimized; }
        [[nodiscard]] bool HasPendingFramebufferResize() const { return m_framebufferResized; }
        void ConsumeFramebufferResize() { m_framebufferResized = false; }

        void SetTitle(const std::string& title);
        void SetEventCallback(const EventCallbackFunction& callback) { m_eventCallback = callback; }

        [[nodiscard]] void* GetBackendHandle() const;
        [[nodiscard]] NativeWindowHandle GetNativeHandle() const;
        [[nodiscard]] Input::InputManager* GetInputManager() { return &m_input; }
        [[nodiscard]] const Input::InputManager* GetInputManager() const { return &m_input; }

        [[nodiscard]] RenderPipeline* GetPipeline() const { return m_pipeline.get(); }
        [[nodiscard]] Result<void> InitAudio(Audio::AudioDevice& device);
        [[nodiscard]] Audio::AudioContext* GetAudioContext() const { return m_audioContext.get(); }
#ifdef SINGULARITY_ENABLE_DEBUG
        void SetDebug(Debug* debug) { m_debug = debug; }
        [[nodiscard]] Debug* GetDebug() const { return m_debug; }
#endif
        void SetScene(Scene::Scene* scene) const { if (m_pipeline) m_pipeline->SetScene(scene); }
        [[nodiscard]] Scene::Scene* GetScene() const { return m_pipeline ? m_pipeline->GetScene() : nullptr; }
        void SetCamera(Components::Camera* camera) const { if (m_pipeline) m_pipeline->SetCamera(camera); }
        void SetRenderTarget(RenderTarget* target) const { if (m_pipeline) m_pipeline->SetRenderTarget(target); }
        [[nodiscard]] RenderTarget* GetRenderTarget() const { return m_pipeline ? m_pipeline->GetRenderTarget() : nullptr; }
        void SetSceneManager(Scene::SceneManager* sceneManager) const { if (m_pipeline) m_pipeline->SetSceneManager(sceneManager); }
    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
        std::unique_ptr<SdlVideoLifetime> m_sdlLifetime;

        bool m_shouldClose = false;
        bool m_minimized = false;
        bool m_framebufferResized = false;
        GraphicsAPI m_api = GraphicsAPI::None;
        ApplicationProperties* m_applicationProperties = nullptr;
        void* m_backendContext = nullptr;
        std::unique_ptr<RenderPipeline> m_pipeline;
        std::unique_ptr<Audio::AudioContext> m_audioContext;
#ifdef SINGULARITY_ENABLE_DEBUG
        Debug* m_debug = nullptr;
#endif
        EventCallbackFunction m_eventCallback;
        Input::InputManager m_input;
    };
}