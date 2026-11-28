#include "singularity/graphics/opengl/shaders.h"

namespace Singularity
{
    namespace OpenGL
    {
        Shader::Shader() = default;

        Shader::Shader(const std::string &vertexShaderPath, const std::string &fragmentShaderPath)
        {
            uint32_t vertexShader = CompileShader(vertexShaderPath, GL_VERTEX_SHADER);
            uint32_t fragmentShader = CompileShader(fragmentShaderPath, GL_FRAGMENT_SHADER);

            m_shaderProgram = glCreateProgram();
            glAttachShader(m_shaderProgram, vertexShader);
            glAttachShader(m_shaderProgram, fragmentShader);
            glLinkProgram(m_shaderProgram);

            int  success;
            char infoLog[512];
            glGetProgramiv(m_shaderProgram, GL_LINK_STATUS, &success);
            if (!success) {
                glGetProgramInfoLog(m_shaderProgram, 512, NULL, infoLog);
                std::cout << "ERROR::SHADER::PROGRAM::LINKING_FAILED\n" << infoLog << std::endl;
            }
            glDeleteShader(vertexShader);
            glDeleteShader(fragmentShader);
        }

        Shader::~Shader()
        {
            if (m_shaderProgram)
                glDeleteProgram(m_shaderProgram);
        }

        Shader::Shader(Shader&& other) noexcept
            : m_shaderProgram(other.m_shaderProgram),
              m_type(other.m_type)
        {
            other.m_shaderProgram = 0;
            other.m_type = 0;
        }

        Shader& Shader::operator=(Shader&& other) noexcept
        {
            if (this != &other)
            {
                if (m_shaderProgram)
                    glDeleteProgram(m_shaderProgram);

                m_shaderProgram = other.m_shaderProgram;
                m_type = other.m_type;

                other.m_shaderProgram = 0;
                other.m_type = 0;
            }

            return *this;
        }

        uint32_t Shader::CompileShader(const std::string &path, uint32_t type)
        {
            uint32_t shader = glCreateShader(type);
            std::string shaderCode = LoadShaderSource(path);
            const char* cShaderCode = shaderCode.c_str();
            glShaderSource(shader, 1, &cShaderCode, nullptr);
            glCompileShader(shader);

            int  success;
            char infoLog[512];
            glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
            if(!success)
            {
                glGetShaderInfoLog(shader, 512, NULL, infoLog);
                switch (type)
                {
                    case GL_VERTEX_SHADER:
                        std::cout << "ERROR::SHADER::VERTEX::COMPILATION_FAILED\n" << infoLog << std::endl;
                        break;
                    case GL_FRAGMENT_SHADER:
                        std::cout << "ERROR::SHADER::FRAGMENT::COMPILATION_FAILED\n" << infoLog << std::endl;
                        break;
                    default:
                        std::cout << "ERROR::SHADER::UNKNOWN::COMPILATION_FAILED\n" << infoLog << std::endl;
                        break;
                }
            }

            return shader;
        }

        void Shader::Bind()
        {
            glUseProgram(m_shaderProgram);
        }

        void Shader::Unbind()
        {
            glUseProgram(0);
        }

        std::string Shader::LoadShaderSource(const std::string &filePath)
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