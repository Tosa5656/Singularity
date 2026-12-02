#include "singularity/graphics/opengl/opengl.h"
#include "singularity/graphics/window.h"
#include "singularity/graphics/vertices.h"
#include <SDL3/SDL.h>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include <chrono>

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

            int srgbCapable = 0;
            if (SDL_GL_GetAttribute(SDL_GL_FRAMEBUFFER_SRGB_CAPABLE, &srgbCapable) && !srgbCapable)
                std::cout << "Warning: OpenGL default framebuffer is not sRGB-capable" << std::endl;

            int depthBits = 0;
            if (SDL_GL_GetAttribute(SDL_GL_DEPTH_SIZE, &depthBits))
                std::cout << "Created OpenGL depth buffer with " << depthBits << " bit(s)" << std::endl;

            glEnable(GL_FRAMEBUFFER_SRGB);
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_LESS);
            glDepthMask(GL_TRUE);
            glEnable(GL_CULL_FACE);
            glCullFace(GL_BACK);
            glFrontFace(GL_CCW);

            std::vector<Vertex> vertices = {
                {{-0.5f, -0.5f,  0.5f}, {0.95f, 0.55f, 0.55f}, {0.0f, 0.0f}, { 0.0f,  0.0f,  1.0f}},
                {{ 0.5f, -0.5f,  0.5f}, {0.95f, 0.55f, 0.55f}, {1.0f, 0.0f}, { 0.0f,  0.0f,  1.0f}},
                {{ 0.5f,  0.5f,  0.5f}, {0.95f, 0.55f, 0.55f}, {1.0f, 1.0f}, { 0.0f,  0.0f,  1.0f}},
                {{-0.5f,  0.5f,  0.5f}, {0.95f, 0.55f, 0.55f}, {0.0f, 1.0f}, { 0.0f,  0.0f,  1.0f}},
                {{ 0.5f, -0.5f, -0.5f}, {0.55f, 0.55f, 0.95f}, {0.0f, 0.0f}, { 0.0f,  0.0f, -1.0f}},
                {{-0.5f, -0.5f, -0.5f}, {0.55f, 0.55f, 0.95f}, {1.0f, 0.0f}, { 0.0f,  0.0f, -1.0f}},
                {{-0.5f,  0.5f, -0.5f}, {0.55f, 0.55f, 0.95f}, {1.0f, 1.0f}, { 0.0f,  0.0f, -1.0f}},
                {{ 0.5f,  0.5f, -0.5f}, {0.55f, 0.55f, 0.95f}, {0.0f, 1.0f}, { 0.0f,  0.0f, -1.0f}},
                {{ 0.5f, -0.5f,  0.5f}, {0.55f, 0.95f, 0.55f}, {0.0f, 0.0f}, { 1.0f,  0.0f,  0.0f}},
                {{ 0.5f, -0.5f, -0.5f}, {0.55f, 0.95f, 0.55f}, {1.0f, 0.0f}, { 1.0f,  0.0f,  0.0f}},
                {{ 0.5f,  0.5f, -0.5f}, {0.55f, 0.95f, 0.55f}, {1.0f, 1.0f}, { 1.0f,  0.0f,  0.0f}},
                {{ 0.5f,  0.5f,  0.5f}, {0.55f, 0.95f, 0.55f}, {0.0f, 1.0f}, { 1.0f,  0.0f,  0.0f}},
                {{-0.5f, -0.5f, -0.5f}, {0.95f, 0.95f, 0.55f}, {0.0f, 0.0f}, {-1.0f,  0.0f,  0.0f}},
                {{-0.5f, -0.5f,  0.5f}, {0.95f, 0.95f, 0.55f}, {1.0f, 0.0f}, {-1.0f,  0.0f,  0.0f}},
                {{-0.5f,  0.5f,  0.5f}, {0.95f, 0.95f, 0.55f}, {1.0f, 1.0f}, {-1.0f,  0.0f,  0.0f}},
                {{-0.5f,  0.5f, -0.5f}, {0.95f, 0.95f, 0.55f}, {0.0f, 1.0f}, {-1.0f,  0.0f,  0.0f}},
                {{-0.5f,  0.5f,  0.5f}, {0.85f, 0.85f, 0.85f}, {0.0f, 0.0f}, { 0.0f,  1.0f,  0.0f}},
                {{ 0.5f,  0.5f,  0.5f}, {0.85f, 0.85f, 0.85f}, {1.0f, 0.0f}, { 0.0f,  1.0f,  0.0f}},
                {{ 0.5f,  0.5f, -0.5f}, {0.85f, 0.85f, 0.85f}, {1.0f, 1.0f}, { 0.0f,  1.0f,  0.0f}},
                {{-0.5f,  0.5f, -0.5f}, {0.85f, 0.85f, 0.85f}, {0.0f, 1.0f}, { 0.0f,  1.0f,  0.0f}},
                {{-0.5f, -0.5f, -0.5f}, {0.55f, 0.85f, 0.95f}, {0.0f, 0.0f}, { 0.0f, -1.0f,  0.0f}},
                {{ 0.5f, -0.5f, -0.5f}, {0.55f, 0.85f, 0.95f}, {1.0f, 0.0f}, { 0.0f, -1.0f,  0.0f}},
                {{ 0.5f, -0.5f,  0.5f}, {0.55f, 0.85f, 0.95f}, {1.0f, 1.0f}, { 0.0f, -1.0f,  0.0f}},
                {{-0.5f, -0.5f,  0.5f}, {0.55f, 0.85f, 0.95f}, {0.0f, 1.0f}, { 0.0f, -1.0f,  0.0f}},
            };

            std::vector<uint32_t> indices = {
                0,  1,  2,  2,  3,  0,
                4,  5,  6,  6,  7,  4,
                8,  9, 10, 10, 11,  8,
                12, 13, 14, 14, 15, 12,
                16, 17, 18, 18, 19, 16,
                20, 21, 22, 22, 23, 20
            };

            m_shader = Shader("shaders/opengl/shader.vert", "shaders/opengl/shader.frag");
            m_vertexBuffer = VertexBuffer(std::move(vertices));
            m_indexBuffer = IndexBuffer(std::move(indices));
            m_uniformBuffer = UniformBuffer(UniformBuffer::CreateInfo{
                0,
                static_cast<GLsizeiptr>(sizeof(UniformBufferObject)),
                GL_DYNAMIC_DRAW
            });
            m_uniformBuffer.BindToShader(m_shader.GetShaderProgramID());

            m_texture = Texture("assets/texture.png");
            m_sampler = Sampler(Singularity::SamplerCreateInfo{
                TextureFilter::eLinear,
                TextureFilter::eLinear,
                TextureMipmapMode::eLinear,
                TextureWrap::eRepeat,
                TextureWrap::eRepeat,
                TextureWrap::eRepeat,
                0.0f,
                1000.0f,
                16.0f,
                TextureCompareOp::eNone
            });

            m_vertexBuffer.BindVertexArray();
            m_indexBuffer.Bind();
            VertexBuffer::UnbindVertexArray();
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
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            int drawableWidth = 0;
            int drawableHeight = 0;
            SDL_GetWindowSizeInPixels(sdlWindow, &drawableWidth, &drawableHeight);
            if (drawableWidth > 0 && drawableHeight > 0)
                glViewport(0, 0, drawableWidth, drawableHeight);

            static const auto startTime = std::chrono::high_resolution_clock::now();
            const auto currentTime = std::chrono::high_resolution_clock::now();
            const float time = std::chrono::duration<float>(currentTime - startTime).count();

            const glm::mat4 model = glm::rotate(
                glm::rotate(
                    glm::mat4(1.0f),
                    time * glm::radians(35.0f),
                    glm::vec3(1.0f, 0.0f, 0.0f)),
                time * glm::radians(50.0f),
                glm::vec3(0.0f, 1.0f, 0.0f));
            const glm::mat4 view = glm::lookAt(
                glm::vec3(2.0f, 2.0f, 2.0f),
                glm::vec3(0.0f, 0.0f, 0.0f),
                glm::vec3(0.0f, 0.0f, 1.0f));
            const glm::mat4 projection = glm::perspective(
                glm::radians(45.0f),
                static_cast<float>(m_window->GetWidth()) / static_cast<float>(m_window->GetHeight()),
                0.1f,
                10.0f);

            UniformBufferObject ubo{};
            ubo.model = model;
            ubo.view = view;
            ubo.projection = projection;
            ubo.normalMatrix = glm::transpose(glm::inverse(ubo.model));
            ubo.lightColor = glm::vec3(1.0f, 1.0f, 1.0f);
            ubo.lightPosition = glm::vec3(0.0f, 0.0f, 3.0f);
            ubo.viewPosition = glm::vec3(glm::inverse(view)[3]);

            m_shader.Bind();
            m_uniformBuffer.Update(ubo);
            m_uniformBuffer.Bind();
            m_texture.Bind(1, m_sampler);

            m_vertexBuffer.BindVertexArray();
            glDrawElements(GL_TRIANGLES, m_indexBuffer.GetIndicesCount(), GL_UNSIGNED_INT, nullptr);
            VertexBuffer::UnbindVertexArray();
            Texture::Unbind(1, m_texture.GetTarget());
            Sampler::Unbind(1);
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

            m_indexBuffer = IndexBuffer();
            m_vertexBuffer = VertexBuffer();
            m_uniformBuffer = UniformBuffer();
            m_texture = Texture();
            m_sampler = Sampler();
            m_shader = Shader();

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