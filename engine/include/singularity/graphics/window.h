#pragma once

#include <string>
#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>

#include "opengl/opengl.h"
#include "vulkan/vulkan.h"
#include <singularitylib_export.h>

#include "SDL3/SDL_events.h"

namespace Singularity
{
    enum class GraphicsAPI
    {
        None,
        Vulkan,
        OpenGL
    };

    struct SINGULARITY_EXPORT WindowProperties
    {
        std::string title = "Singularity Engine";
        uint32_t width = 1280;
        uint32_t height = 720;
        GraphicsAPI api = GraphicsAPI::None;
        bool resizable = true;
        bool hight_dpi = true;
    };

    struct SINGULARITY_EXPORT NativeWindowHandle
    {
        void* WindowHandle = nullptr;
        void* DisplayHandle = nullptr;
    };

    class SdlVideoLifetime;

    class SINGULARITY_EXPORT Window
    {
    public:
        using EventCallbackFunction = std::function<void(void* rawSDLEvent)>;

        explicit Window(const WindowProperties& props = WindowProperties());
        ~Window();

        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;
        Window(Window&&) noexcept;
        Window& operator=(Window&&) noexcept;

        void HandleEvent(SDL_Event* event);
        void Update();
        
        uint32_t GetWidth() const;
        uint32_t GetHeight() const;
        void GetPixelSize(uint32_t& outWidth, uint32_t& outHeight) const;
        GraphicsAPI GetGraphicsAPI() const;
        std::string GetTitle() const;

        bool ShouldClose() const { return m_shouldClose; }
        bool IsMinimized() const { return m_minimized; }

        void SetTitle(const std::string& title);
        void SetEventCallback(const EventCallbackFunction& callback) { m_eventCallback = callback; }

        void* GetBackendHandle() const;
        NativeWindowHandle GetNativeHandle() const;
    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
        std::unique_ptr<SdlVideoLifetime> m_sdlLifetime;

        bool m_shouldClose = false;
        bool m_minimized = false;
        GraphicsAPI m_api = GraphicsAPI::None;
        std::unique_ptr<RenderPipeline> m_pipeline;
        EventCallbackFunction m_eventCallback;
    };

    struct SINGULARITY_EXPORT Version
    {
        uint32_t major = 0;
        uint32_t minor = 0;
        uint32_t patch = 1;
    };

    struct SINGULARITY_EXPORT ApplicationProperties
    {
        std::string title = "Singularity Engine";
        Version version;
    };

    class SINGULARITY_EXPORT Application
    {
    public:
        explicit Application(const ApplicationProperties& properties = ApplicationProperties());
        ~Application();

        Application(const Application&) = delete;
        Application& operator=(const Application&) = delete;
        Application(Application&&) noexcept;
        Application& operator=(Application&&) noexcept;

        Window* CreateWindow(const WindowProperties& properties = WindowProperties());
        void DestroyWindow(Window* window);

        bool IsRunning() const { return m_isRunning; }

        void PollEvents();
        void Destroy();
    private:
        static std::unordered_map<SDL_WindowID, Window*> s_windows;

        ApplicationProperties m_appProperties;
        bool m_isRunning = false;
    };
}