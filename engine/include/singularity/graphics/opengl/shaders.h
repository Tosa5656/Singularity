#pragma once

#ifndef SINGULARITY_ENABLE_OPENGL
#error "OpenGL not enabled in CMake!"
#endif

#include <glad/gl.h>
#include <singularitylib_export.h>
#include <string>
#include <fstream>
#include <sstream>
#include <iostream>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace Singularity
{
    namespace OpenGL
    {
        struct SINGULARITY_EXPORT ShaderSources
        {
            std::string vertex;
            std::string fragment;
        };

        class SINGULARITY_EXPORT Shader
        {
        public:
            Shader();
            explicit Shader(const std::string &vertexShaderPath, const std::string &fragmentShaderPath);
            explicit Shader(const ShaderSources& sources);
            ~Shader();

            Shader(const Shader&) = delete;
            Shader& operator=(const Shader&) = delete;
            Shader(Shader&& other) noexcept;
            Shader& operator=(Shader&& other) noexcept;

            void Bind();
            static void Unbind();

            void SetUniform(const std::string& name, bool value);
            void SetUniform(const std::string& name, int value);
            void SetUniform(const std::string& name, unsigned int value);
            void SetUniform(const std::string& name, float value);
            void SetUniform(const std::string& name, const glm::vec2& value);
            void SetUniform(const std::string& name, const glm::vec3& value);
            void SetUniform(const std::string& name, const glm::vec4& value);
            void SetUniform(const std::string& name, const glm::ivec2& value);
            void SetUniform(const std::string& name, const glm::mat3& value);
            void SetUniform(const std::string& name, const glm::mat4& value);

            uint32_t GetShaderProgramID() const { return m_shaderProgram; };
        private:
            static std::string LoadShaderSource(const std::string& filePath);
            GLint GetUniformLocation(const std::string& name) const;

            uint32_t m_shaderProgram = 0;
            uint32_t m_type = 0;
            mutable std::unordered_map<std::string, GLint> m_uniformLocationCache;
        };
    }
}