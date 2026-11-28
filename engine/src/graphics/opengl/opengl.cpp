#include "singularity/graphics/opengl/opengl.h"
#include "singularity/graphics/window.h"
#include <SDL3/SDL.h>
#include <stdexcept>
#include <string>
#include <fstream>
#include <sstream>
#include <iostream>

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

            float vertices[] = {
                -0.5f, -0.5f, 0.0f, 1.0f, 1.0f, 1.0f,
                 0.5f, -0.5f, 0.0f, 0.0f, 1.0f, 0.0f,
                 0.0f,  0.5f, 0.0f, 0.0f, 0.0f, 1.0f
            };

            uint32_t vertexShader;
            vertexShader = glCreateShader(GL_VERTEX_SHADER);
            std::string vertexCode = LoadShaderSource("shaders/opengl/shader.vert");
            const char* vShaderCode = vertexCode.c_str();
            glShaderSource(vertexShader, 1, &vShaderCode, NULL);
            glCompileShader(vertexShader);

            int  success;
            char infoLog[512];
            glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &success);
            if(!success)
            {
                glGetShaderInfoLog(vertexShader, 512, NULL, infoLog);
                std::cout << "ERROR::SHADER::VERTEX::COMPILATION_FAILED\n" << infoLog << std::endl;
            }

            uint32_t fragmentShader;
            fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
            std::string fragmentCode = LoadShaderSource("shaders/opengl/shader.frag");
            const char* fShaderCode = fragmentCode.c_str();
            glShaderSource(fragmentShader, 1, &fShaderCode, NULL);
            glCompileShader(fragmentShader);

            glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &success);
            if(!success)
            {
                glGetShaderInfoLog(fragmentShader, 512, NULL, infoLog);
                std::cout << "ERROR::SHADER::FRAGMENT::COMPILATION_FAILED\n" << infoLog << std::endl;
            }

            m_shaderProgram = glCreateProgram();
            glAttachShader(m_shaderProgram, vertexShader);
            glAttachShader(m_shaderProgram, fragmentShader);
            glLinkProgram(m_shaderProgram);

            glGetProgramiv(m_shaderProgram, GL_LINK_STATUS, &success);
            if (!success) {
                glGetProgramInfoLog(m_shaderProgram, 512, NULL, infoLog);
                std::cout << "ERROR::SHADER::PROGRAM::LINKING_FAILED\n" << infoLog << std::endl;
            }
            glDeleteShader(vertexShader);
            glDeleteShader(fragmentShader);

            glGenVertexArrays(1, &m_VAO);
            glGenBuffers(1, &m_VBO);

            glBindVertexArray(m_VAO);

            glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
            glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
            glEnableVertexAttribArray(0);

            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
            glEnableVertexAttribArray(1);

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

            glUseProgram(m_shaderProgram);
            glBindVertexArray(m_VAO);
            glDrawArrays(GL_TRIANGLES, 0, 3);

            SDL_GL_SwapWindow(sdlWindow);
        }

        void OpenGLRenderPipeline::Destroy()
        {
            glDeleteVertexArrays(1, &m_VAO);
            glDeleteBuffers(1, &m_VBO);
            glDeleteProgram(m_shaderProgram);

            if (m_context)
            {
                SDL_GL_MakeCurrent(nullptr, nullptr);
                SDL_GL_DestroyContext(static_cast<SDL_GLContext>(m_context));
                m_context = nullptr;
            }
            RenderPipeline::Destroy();
        }

        std::string OpenGLRenderPipeline::LoadShaderSource(const std::string& filePath)
        {
            std::ifstream shaderFile(filePath);

            if (!shaderFile.is_open())
            {
                std::cerr << "Failed to open " << filePath << std::endl;
                return "";
            }

            std::stringstream shaderStream;
            shaderStream << shaderFile.rdbuf();
            shaderFile.close();

            return shaderStream.str();
        }
    }
}