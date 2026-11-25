#include "singularity/graphics/opengl/opengl.h"
#include "singularity/graphics/window.h"
#include <SDL3/SDL.h>
#include <stdexcept>

namespace Singularity
{
    namespace OpenGL
    {
        OpenGLRenderPipeline::OpenGLRenderPipeline() = default;

        OpenGLRenderPipeline::~OpenGLRenderPipeline()
        {
            Destroy();
        }

        void OpenGLRenderPipeline::Init(ApplicationProperties* application_properties, Window* window)
        {
            RenderPipeline::Init(application_properties, window);

            SDL_Window* sdlWindow = static_cast<SDL_Window*>(window->GetBackendHandle());

            SDL_GLContext context = SDL_GL_CreateContext(sdlWindow);
            if (!context)
                throw std::runtime_error(std::string("Failed to created OpenGL context with SDL: ") + SDL_GetError());

            m_context = context;

            if (!SDL_GL_MakeCurrent(sdlWindow, context))
            {
                std::string error = SDL_GetError();
                SDL_GL_DestroyContext(context);
                m_context = nullptr;
                throw std::runtime_error(std::string("Failed to make OpenGL context with SDL: ") + error);
            }

            int version = gladLoadGL(reinterpret_cast<GLADloadfunc>(SDL_GL_GetProcAddress));
            if (!version)
            {
                SDL_GL_DestroyContext(context);
                m_context = nullptr;
                throw std::runtime_error("Failed to initialize GLAD!");
            }

            std::cout << "Loaded OpenGL v" << GLAD_VERSION_MAJOR(version) << "." << GLAD_VERSION_MINOR(version) << std::endl;
            SDL_GL_SetSwapInterval(1);
        }

        void OpenGLRenderPipeline::Draw()
        {
            if (!m_context || !m_window)
                return;

            SDL_Window* sdlWindow = static_cast<SDL_Window*>(m_window->GetBackendHandle());

            if (!SDL_GL_MakeCurrent(sdlWindow, static_cast<SDL_GLContext>(m_context)))
            {
                std::string error = SDL_GetError();
                throw std::runtime_error(std::string("Failed to make OpenGL context with SDL: ") + error);
            }

            glClearColor(0.15f, 0.2f, 0.3f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);

            SDL_GL_SwapWindow(sdlWindow);
        }

        void OpenGLRenderPipeline::Destroy()
        {
            if (m_context)
            {
                SDL_GL_MakeCurrent(nullptr, nullptr);
                SDL_GL_DestroyContext(static_cast<SDL_GLContext>(m_context));
                m_context = nullptr;
            }
            RenderPipeline::Destroy();
        }
    }
}