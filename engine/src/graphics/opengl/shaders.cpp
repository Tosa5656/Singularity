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

        void Shader::SetUniform(const std::string& name, bool value)
        {
            glUniform1i(GetUniformLocation(name), static_cast<int>(value));
        }

        void Shader::SetUniform(const std::string& name, int value)
        {
            glUniform1i(GetUniformLocation(name), value);
        }

        void Shader::SetUniform(const std::string& name, unsigned int value)
        {
            glUniform1ui(GetUniformLocation(name), value);
        }

        void Shader::SetUniform(const std::string& name, float value)
        {
            glUniform1f(GetUniformLocation(name), value);
        }

        void Shader::SetUniform(const std::string& name, const glm::vec2& value)
        {
            glUniform2fv(GetUniformLocation(name), 1, glm::value_ptr(value));
        }

        void Shader::SetUniform(const std::string& name, const glm::vec3& value)
        {
            glUniform3fv(GetUniformLocation(name), 1, glm::value_ptr(value));
        }

        void Shader::SetUniform(const std::string& name, const glm::vec4& value)
        {
            glUniform4fv(GetUniformLocation(name), 1, glm::value_ptr(value));
        }

        void Shader::SetUniform(const std::string& name, const glm::ivec2& value)
        {
            glUniform2iv(GetUniformLocation(name), 1, glm::value_ptr(value));
        }

        void Shader::SetUniform(const std::string& name, const glm::mat3& value)
        {
            glUniformMatrix3fv(GetUniformLocation(name), 1, GL_FALSE, glm::value_ptr(value));
        }

        void Shader::SetUniform(const std::string& name, const glm::mat4& value)
        {
            glUniformMatrix4fv(GetUniformLocation(name), 1, GL_FALSE, glm::value_ptr(value));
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

        GLint Shader::GetUniformLocation(const std::string& name) const
        {
            auto it = m_uniformLocationCache.find(name);
            if (it != m_uniformLocationCache.end())
            {
                return it->second;
            }

            GLint location = glGetUniformLocation(m_shaderProgram, name.c_str());
            m_uniformLocationCache[name] = location;
            return location;
        }
    }
}