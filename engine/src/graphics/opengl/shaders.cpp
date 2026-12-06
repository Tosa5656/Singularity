#include "singularity/graphics/opengl/shaders.h"
#include "singularity/utils/logger.h"

#include <stdexcept>
#include <string>

namespace Singularity
{
    namespace OpenGL
    {
        namespace
        {
            const char* GetShaderStageName(uint32_t type)
            {
                switch (type)
                {
                    case GL_VERTEX_SHADER: return "VERTEX";
                    case GL_FRAGMENT_SHADER: return "FRAGMENT";
                    default: return "UNKNOWN";
                }
            }

            uint32_t CompileShaderSource(const std::string& source, uint32_t type)
            {
                const uint32_t shader = glCreateShader(type);
                const char* shaderCode = source.c_str();
                glShaderSource(shader, 1, &shaderCode, nullptr);
                glCompileShader(shader);

                int success = 0;
                char infoLog[512];
                glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
                if (!success)
                {
                    glGetShaderInfoLog(shader, 512, nullptr, infoLog);
                    Utils::Logger::LogError("OpenGL", std::string("Shader ") + GetShaderStageName(type) +
                        " compilation failed:\n" + infoLog, Utils::LoggerErrorType::NonCritical);
                }

                return shader;
            }

            uint32_t LinkShaderProgram(uint32_t vertexShader, uint32_t fragmentShader)
            {
                const uint32_t program = glCreateProgram();
                glAttachShader(program, vertexShader);
                glAttachShader(program, fragmentShader);
                glLinkProgram(program);

                int success = 0;
                char infoLog[512];
                glGetProgramiv(program, GL_LINK_STATUS, &success);
                if (!success)
                {
                    glGetProgramInfoLog(program, 512, nullptr, infoLog);
                    Utils::Logger::LogError("OpenGL", std::string("Shader program linking failed:\n") + infoLog,
                        Utils::LoggerErrorType::NonCritical);
                }

                glDeleteShader(vertexShader);
                glDeleteShader(fragmentShader);

                return program;
            }
        }

        Shader::Shader() = default;

        Shader::Shader(const std::string &vertexShaderPath, const std::string &fragmentShaderPath)
        {
            const std::string vertexSource = LoadShaderSource(vertexShaderPath);
            const std::string fragmentSource = LoadShaderSource(fragmentShaderPath);
            if (vertexSource.empty() || fragmentSource.empty())
                throw std::runtime_error("Failed to load shader sources");

            m_shaderProgram = LinkShaderProgram(
                CompileShaderSource(vertexSource, GL_VERTEX_SHADER),
                CompileShaderSource(fragmentSource, GL_FRAGMENT_SHADER));
        }

        Shader::Shader(const ShaderSources& sources)
        {
            if (sources.vertex.empty() || sources.fragment.empty())
                throw std::runtime_error("Cannot create an OpenGL shader from empty sources");

            m_shaderProgram = LinkShaderProgram(
                CompileShaderSource(sources.vertex, GL_VERTEX_SHADER),
                CompileShaderSource(sources.fragment, GL_FRAGMENT_SHADER));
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
                Utils::Logger::LogError("OpenGL", "Failed to open shader source: " + filePath,
                    Utils::LoggerErrorType::NonCritical);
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