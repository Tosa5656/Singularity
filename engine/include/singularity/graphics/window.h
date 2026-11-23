#pragma once

#include <string>
#include <cstdint>
#include <functional>
#include <memory>

#include "opengl/opengl.h"
#include "vulkan/vulkan.h"
#include <singularitylib_export.h>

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

        void PollEvents();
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

        bool m_shouldClose = false;
        bool m_minimized = false;
        GraphicsAPI m_api = GraphicsAPI::None;
        std::unique_ptr<RenderPipeline> m_pipeline;
        EventCallbackFunction m_eventCallback;
    };
}