#include "singularity/graphics/window.h"

#include <SDL3/SDL.h>
#include <stdexcept>
#include <iostream>

namespace Singularity
{
    static uint32_t s_SDLWindowCount = 0;

    struct Window::Impl
    {
        SDL_Window* handle = nullptr;
        WindowProperties properties;
    };

    Window::Window(const WindowProperties& properties) : m_impl(std::make_unique<Impl>()) 
    {
        m_impl->properties = properties;

        if (s_SDLWindowCount == 0)
        {
            if (!SDL_Init(SDL_INIT_VIDEO))
            {
                throw std::runtime_error(std::string("Failed to initialize SDL3: ") + SDL_GetError());
            }
        }

        SDL_WindowFlags flags = 0;
        if (properties.resizable) flags |= SDL_WINDOW_RESIZABLE;
        if (properties.hight_dpi)   flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;

        switch (properties.api)
        {
            case GraphicsAPI::Vulkan:
                flags |= SDL_WINDOW_VULKAN;
                break;
            case GraphicsAPI::OpenGL:
                flags |= SDL_WINDOW_OPENGL;

                SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
                SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
                SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
                break;
            case GraphicsAPI::None:
                break;
        }

        m_impl->handle = SDL_CreateWindow(
            properties.title.c_str(),
            static_cast<int>(properties.width),
            static_cast<int>(properties.height),
            flags
        );

        if (!m_impl->handle)
        {
            throw std::runtime_error(std::string("Failed to create SDL3 window: ") + SDL_GetError());
        }

        switch (properties.api)
        {
            case GraphicsAPI::Vulkan:
                m_pipeline = std::make_unique<Vulkan::VulkanRenderPipeline>();
                m_pipeline->Init(this);
                break;
            case GraphicsAPI::OpenGL:
                m_pipeline = std::make_unique<OpenGL::OpenGLRenderPipeline>();
                m_pipeline->Init(this);
                break;
            case GraphicsAPI::None:
                m_pipeline = std::make_unique<NoneRenderPipeline>();
                m_pipeline->Init(this);
                break;
        }

        ++s_SDLWindowCount;
    }

    Window::~Window()
    {
        if (m_pipeline)
        {
            m_pipeline->Destroy();
        }

        if (m_impl && m_impl->handle)
        {
            SDL_DestroyWindow(m_impl->handle);
            --s_SDLWindowCount;

            if (s_SDLWindowCount == 0)
            {
                SDL_QuitSubSystem(SDL_INIT_VIDEO);
                SDL_Quit();
            }
        }
    }

    Window::Window(Window&&) noexcept = default;
    Window& Window::operator=(Window&&) noexcept = default;

    void Window::PollEvents()
    {
        SDL_Event event;
        while (SDL_PollEvent(&event))
        {
            if (m_eventCallback)
                m_eventCallback(&event);

            if (event.type == SDL_EVENT_QUIT)
            {
                m_shouldClose = true;
            } 
            else if (event.window.windowID == SDL_GetWindowID(m_impl->handle))
            {
                switch (event.type)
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
                        m_impl->properties.width = static_cast<uint32_t>(event.window.data1);
                        m_impl->properties.height = static_cast<uint32_t>(event.window.data2);
                        break;
                }
            }
        }
    }

    void Window::Update()
    {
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