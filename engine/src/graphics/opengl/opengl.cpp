#include "singularity/graphics/opengl/opengl.h"
#include "singularity/graphics/window.h"
#include "singularity/graphics/vertices.h"
#include <SDL3/SDL.h>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>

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

            const std::array<Vertex, 3> vertices = {
                Vertex{{-0.5f, -0.5f, 0.0f}, {1.0f, 1.0f, 1.0f}},
                Vertex{{ 0.5f, -0.5f, 0.0f}, {0.0f, 1.0f, 0.0f}},
                Vertex{{ 0.0f,  0.5f, 0.0f}, {0.0f, 0.0f, 1.0f}}
            };

            m_shader = Shader("shaders/opengl/shader.vert", "shaders/opengl/shader.frag");

            glGenVertexArrays(1, &m_VAO);
            glGenBuffers(1, &m_VBO);

            glBindVertexArray(m_VAO);

            glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
            glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices.data(), GL_STATIC_DRAW);

            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                                  reinterpret_cast<const void*>(offsetof(Vertex, position)));
            glEnableVertexAttribArray(0);

            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                                  reinterpret_cast<const void*>(offsetof(Vertex, color)));
            glEnableVertexAttribArray(1);

            m_vertexCount = static_cast<GLsizei>(vertices.size());

            glBindBuffer(GL_ARRAY_BUFFER, 0);
            glBindVertexArray(0);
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

            m_shader.Bind();
            glBindVertexArray(m_VAO);
            glDrawArrays(GL_TRIANGLES, 0, m_vertexCount);
            m_shader.Unbind();

            SDL_GL_SwapWindow(sdlWindow);
        }

        void OpenGLRenderPipeline::Destroy()
        {
            if (m_context && m_window)
            {
                SDL_Window* sdlWindow = static_cast<SDL_Window*>(m_window->GetBackendHandle());
                SDL_GL_MakeCurrent(sdlWindow, static_cast<SDL_GLContext>(m_context));
            }

            if (m_VAO)
            {
                glDeleteVertexArrays(1, &m_VAO);
                m_VAO = 0;
            }

            if (m_VBO)
            {
                glDeleteBuffers(1, &m_VBO);
                m_VBO = 0;
            }

            m_shader = Shader();
            m_vertexCount = 0;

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