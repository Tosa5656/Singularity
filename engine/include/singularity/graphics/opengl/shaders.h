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

namespace Singularity
{
    namespace OpenGL
    {
        class SINGULARITY_EXPORT Shader
        {
        public:
            Shader();
            explicit Shader(const std::string &vertexShaderPath, const std::string &fragmentShaderPath);
            ~Shader();

            Shader(const Shader&) = delete;
            Shader& operator=(const Shader&) = delete;
            Shader(Shader&& other) noexcept;
            Shader& operator=(Shader&& other) noexcept;

            void Bind();
            static void Unbind();

            uint32_t GetShaderProgramID() const { return m_shaderProgram; };
        private:
            uint32_t CompileShader(const std::string &path, uint32_t type);

            static std::string LoadShaderSource(const std::string& filePath);

            uint32_t m_shaderProgram = 0;
            uint32_t m_type = 0;
        };
    }
}