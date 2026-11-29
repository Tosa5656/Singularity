#pragma once

#ifndef SINGULARITY_ENABLE_OPENGL
#error "OpenGL not enabled in CMake!"
#endif

#include <glad/gl.h>
#include <singularitylib_export.h>
#include "buffer.h"

#include <string>

namespace Singularity
{
    namespace OpenGL
    {
        class SINGULARITY_EXPORT UniformBuffer : public Buffer
        {
        public:
            struct CreateInfo
            {
                GLuint binding = 0;
                GLsizeiptr size = 0;
                GLenum usage = GL_DYNAMIC_DRAW;
                std::string blockName = "UniformBuffer_std140";
            };

            UniformBuffer() noexcept = default;
            explicit UniformBuffer(const CreateInfo& createInfo);
            ~UniformBuffer() override = default;

            UniformBuffer(const UniformBuffer&) = delete;
            UniformBuffer& operator=(const UniformBuffer&) = delete;
            UniformBuffer(UniformBuffer&& other) noexcept = default;
            UniformBuffer& operator=(UniformBuffer&& other) noexcept = default;

            void Update(const void* data, GLsizeiptr size);

            template <typename T>
            void Update(const T& data)
            {
                Update(&data, static_cast<GLsizeiptr>(sizeof(T)));
            }

            void Bind() const noexcept;
            void BindToShader(GLuint shaderProgram) const;

            [[nodiscard]] GLuint GetBinding() const noexcept { return m_binding; }
            [[nodiscard]] const std::string& GetBlockName() const noexcept { return m_blockName; }
        private:
            GLuint m_binding = 0;
            std::string m_blockName;
        };
    }
}
