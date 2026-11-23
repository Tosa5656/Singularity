#include "singularity/graphics/opengl/opengl.h"
#include "singularity/graphics/window.h"
#include <SDL3/SDL.h>

namespace Singularity
{
    namespace OpenGL
    {
        OpenGLRenderPipeline::OpenGLRenderPipeline()
        {

        }

        OpenGLRenderPipeline::~OpenGLRenderPipeline()
        {

        }

        void OpenGLRenderPipeline::Init(Window* window)
        {
            m_window = window;
            SDL_Window* sdlWindow = static_cast<SDL_Window *>(window->GetBackendHandle());

            SDL_GLContext context = SDL_GL_CreateContext(sdlWindow);
            if (!context)
            {
                fprintf(stderr, "SDL_GL_CreateContext failed: %s\n", SDL_GetError());
                SDL_DestroyWindow(sdlWindow);
                SDL_Quit();
                return;
            }

            if (!SDL_GL_MakeCurrent(sdlWindow, context))
            {
                fprintf(stderr, "SDL_GL_MakeCurrent failed: %s\n", SDL_GetError());
                SDL_GL_DestroyContext(context);
                SDL_DestroyWindow(sdlWindow);
                SDL_Quit();
                return;
            }

            int version = gladLoadGL((GLADloadfunc)SDL_GL_GetProcAddress);
            if (!version)
            {
                fprintf(stderr, "Failed to initialize GLAD\n");
                SDL_GL_DestroyContext(context);
                SDL_DestroyWindow(sdlWindow);
                SDL_Quit();
                return;
            }

            printf("Loaded OpenGL %d.%d\n", GLAD_VERSION_MAJOR(version), GLAD_VERSION_MINOR(version));

            SDL_GL_SetSwapInterval(1);
        }

        void OpenGLRenderPipeline::Draw()
        {
            glClearColor(0.15f, 0.2f, 0.3f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);

            SDL_GL_SwapWindow(static_cast<SDL_Window *>(m_window->GetBackendHandle()));
        }

        void OpenGLRenderPipeline::Destroy()
        {

        }
    }
}
