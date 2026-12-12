#include "singularity/graphics/window.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <stdexcept>
#include <vector>

#include "singularity/core/sdl_video_lifetime.h"
#include "singularity/core/window_event_utils.h"
#include "singularity/audio/audio.h"
#ifdef SINGULARITY_ENABLE_DEBUG
#include "singularity/debug/debug.h"
#endif

namespace Singularity
{
    struct Window::Impl
    {
        SDL_Window* handle = nullptr;
        WindowProperties properties;
    };

    Window::Window(const WindowProperties& properties,
                   ApplicationProperties* applicationProperties,
                   void* backendContext)
        : m_impl(std::make_unique<Impl>()),
          m_sdlLifetime(std::make_unique<SdlVideoLifetime>()),
          m_applicationProperties(applicationProperties),
          m_backendContext(backendContext)
    {
        m_impl->properties = properties;

        SDL_WindowFlags flags = 0;
        if (properties.resizable) flags |= SDL_WINDOW_RESIZABLE;
        if (properties.high_dpi)   flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;

        switch (properties.api)
        {
#ifdef SINGULARITY_ENABLE_VULKAN
            case GraphicsAPI::Vulkan:
                flags |= SDL_WINDOW_VULKAN;
                break;
#else
            case GraphicsAPI::Vulkan:
                break;
#endif
#ifdef SINGULARITY_ENABLE_OPENGL
            case GraphicsAPI::OpenGL:
                flags |= SDL_WINDOW_OPENGL;

                SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
                SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
                SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
                SDL_GL_SetAttribute(SDL_GL_FRAMEBUFFER_SRGB_CAPABLE, 1);
                SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
                break;
#else
            case GraphicsAPI::OpenGL:
                break;
#endif
            case GraphicsAPI::None:
                break;
        }

        m_impl->handle = SDL_CreateWindow(
            properties.title.c_str(),
            static_cast<int>(properties.width),
            static_cast<int>(properties.height),
            flags
        );

        SDL_GL_SetSwapInterval(properties.vsync);

        if (!m_impl->handle)
        {
            throw std::runtime_error(std::string("Failed to create SDL3 window: ") + SDL_GetError());
        }

        try
        {
            switch (properties.api)
            {
#ifdef SINGULARITY_ENABLE_VULKAN
                case GraphicsAPI::Vulkan:
                {
                    auto vulkanPipeline = std::make_unique<Vulkan::VulkanRenderPipeline>();
                    vulkanPipeline->SetInstance(static_cast<Vulkan::Instance*>(m_backendContext));
                    m_pipeline = std::move(vulkanPipeline);
                    m_pipeline->Init(m_applicationProperties, this);
                    break;
                }
#else
                case GraphicsAPI::Vulkan:
                    throw std::runtime_error("Vulkan backend is disabled in this build");
#endif
#ifdef SINGULARITY_ENABLE_OPENGL
                case GraphicsAPI::OpenGL:
                    m_pipeline = std::make_unique<OpenGL::OpenGLRenderPipeline>();
                    m_pipeline->Init(m_applicationProperties, this);
                    break;
#else
                case GraphicsAPI::OpenGL:
                    throw std::runtime_error("OpenGL backend is disabled in this build");
#endif
                case GraphicsAPI::None:
                    m_pipeline = std::make_unique<NoneRenderPipeline>();
                    m_pipeline->Init(m_applicationProperties, this);
                    break;
            }
        }
        catch (...)
        {
            SDL_DestroyWindow(m_impl->handle);
            m_impl->handle = nullptr;
            throw;
        }

        m_input.SetWindow(m_impl->handle);
    }

    Window::~Window()
    {
#ifdef SINGULARITY_ENABLE_DEBUG
        if (m_debug)
        {
            m_debug->Shutdown();
            m_debug = nullptr;
        }
#endif

        if (m_pipeline)
            m_pipeline->Destroy();

        m_audioContext.reset();

        if (m_impl && m_impl->handle)
        {
            SDL_DestroyWindow(m_impl->handle);
            m_impl->handle = nullptr;
        }
    }

    Window::Window(Window&& other) noexcept
        : m_impl(std::move(other.m_impl)),
          m_sdlLifetime(std::move(other.m_sdlLifetime)),
          m_shouldClose(other.m_shouldClose),
          m_minimized(other.m_minimized),
          m_framebufferResized(other.m_framebufferResized),
          m_api(other.m_api),
          m_applicationProperties(other.m_applicationProperties),
          m_backendContext(other.m_backendContext),
          m_pipeline(std::move(other.m_pipeline)),
          m_audioContext(std::move(other.m_audioContext)),
#ifdef SINGULARITY_ENABLE_DEBUG
          m_debug(other.m_debug),
#endif
          m_eventCallback(std::move(other.m_eventCallback)),
          m_input(std::move(other.m_input))
    {
#ifdef SINGULARITY_ENABLE_DEBUG
        other.m_debug = nullptr;
#endif
        other.m_shouldClose = false;
        other.m_minimized = false;
        other.m_framebufferResized = false;
        other.m_api = GraphicsAPI::None;
    }

    Window& Window::operator=(Window&& other) noexcept
    {
        if (this == &other)
            return *this;

#ifdef SINGULARITY_ENABLE_DEBUG
        if (m_debug)
        {
            m_debug->Shutdown();
            m_debug = nullptr;
        }
#endif

        if (m_pipeline)
        {
            m_pipeline->Destroy();
            m_pipeline.reset();
        }

        m_audioContext.reset();

        if (m_impl && m_impl->handle)
        {
            SDL_DestroyWindow(m_impl->handle);
            m_impl->handle = nullptr;
        }

        m_impl.reset();
        m_sdlLifetime.reset();

        m_impl = std::move(other.m_impl);
        m_sdlLifetime = std::move(other.m_sdlLifetime);
        m_shouldClose = other.m_shouldClose;
        m_minimized = other.m_minimized;
        m_framebufferResized = other.m_framebufferResized;
        m_api = other.m_api;
        m_applicationProperties = other.m_applicationProperties;
        m_backendContext = other.m_backendContext;
        m_pipeline = std::move(other.m_pipeline);
        m_audioContext = std::move(other.m_audioContext);
#ifdef SINGULARITY_ENABLE_DEBUG
        m_debug = other.m_debug;
#endif
        m_eventCallback = std::move(other.m_eventCallback);
        m_input = std::move(other.m_input);

#ifdef SINGULARITY_ENABLE_DEBUG
        other.m_debug = nullptr;
#endif
        other.m_shouldClose = false;
        other.m_minimized = false;
        other.m_framebufferResized = false;
        other.m_api = GraphicsAPI::None;
        return *this;
    }

    void Window::HandleEvent(SDL_Event* event)
    {
        if (!event || !m_impl || !m_impl->handle)
            return;

        if (m_eventCallback)
            m_eventCallback(event);

        if (event->type == SDL_EVENT_QUIT)
        {
            m_shouldClose = true;
            return;
        }

        SDL_WindowID windowID{};
        if (!TryGetEventWindowID(*event, windowID))
            return;

        if (windowID != SDL_GetWindowID(m_impl->handle))
            return;

#ifdef SINGULARITY_ENABLE_DEBUG
        if (m_debug)
            m_debug->ProcessEvent(*event);
#endif

        switch (event->type)
        {
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                m_shouldClose = true;
                break;
            case SDL_EVENT_WINDOW_MINIMIZED:
                m_minimized = true;
                break;
            case SDL_EVENT_WINDOW_RESTORED:
                m_minimized = false;
                break;
            case SDL_EVENT_WINDOW_RESIZED:
                m_impl->properties.width = static_cast<uint32_t>(event->window.data1);
                m_impl->properties.height = static_cast<uint32_t>(event->window.data2);
                m_framebufferResized = true;
                break;
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                m_framebufferResized = true;
                break;
            default:
                break;
        }
    }

    void Window::UpdateInput()
    {
        if (m_impl && m_impl->handle)
            m_input.Update();
    }

    Result<void> Window::InitAudio(Audio::AudioDevice& device)
    {
        if (m_audioContext)
            return Result<void>();

        auto context = std::make_unique<Audio::AudioContext>();
        if (const Result<void> result = context->Init(device); !result)
            return result;

        m_audioContext = std::move(context);
        return Result<void>();
    }

    void Window::Render()
    {
        if (m_audioContext)
            (void)m_audioContext->MakeContextCurrent();

        if (m_pipeline)
            m_pipeline->Draw();
    }

    uint32_t Window::GetWidth() const { return m_impl->properties.width; }
    uint32_t Window::GetHeight() const { return m_impl->properties.height; }

    void Window::GetPixelSize(uint32_t& outWidth, uint32_t& outHeight) const
    {
        int w = 0, h = 0;
        SDL_GetWindowSizeInPixels(m_impl->handle, &w, &h);
        outWidth = static_cast<uint32_t>(w);
        outHeight = static_cast<uint32_t>(h);
    }

    std::string Window::GetTitle() const { return m_impl->properties.title; }

    GraphicsAPI Window::GetGraphicsAPI() const { return m_impl->properties.api; }

    void Window::SetTitle(const std::string& title)
    {
        m_impl->properties.title = title;
        SDL_SetWindowTitle(m_impl->handle, title.c_str());
    }

    void* Window::GetBackendHandle() const
    {
        return m_impl->handle;
    }

    NativeWindowHandle Window::GetNativeHandle() const
    {
        NativeWindowHandle native{};
        SDL_PropertiesID properties = SDL_GetWindowProperties(m_impl->handle);

    #if defined(_WIN32)
        native.WindowHandle = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
        native.DisplayHandle = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_INSTANCE_POINTER, nullptr);
    #elif defined(__linux__)
        if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "wayland") == 0)
        {
            native.DisplayHandle = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr);
            native.WindowHandle = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr);
        }
        else
        {
            native.DisplayHandle = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
            native.WindowHandle = reinterpret_cast<void*>(SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
        }
    #elif defined(__APPLE__)
        native.WindowHandle = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
    #endif

        return native;
    }
}