#pragma once

#ifndef SINGULARITY_ENABLE_OPENGL
#error "OpenGL not enabled in CMake!"
#endif

#include <glad/gl.h>
#include <singularitylib_export.h>

namespace Singularity
{
    namespace OpenGL
    {
        class SINGULARITY_EXPORT Buffer
        {
        public:
            struct CreateInfo
            {
                GLenum target = GL_ARRAY_BUFFER;
                GLsizeiptr size = 0;
                GLenum usage = GL_STATIC_DRAW;
                const void* initialData = nullptr;
                bool allocateStorageOnly = false;
            };

            Buffer() noexcept = default;
            virtual ~Buffer();

            Buffer(const Buffer&) = delete;
            Buffer& operator=(const Buffer&) = delete;
            Buffer(Buffer&& other) noexcept;
            Buffer& operator=(Buffer&& other) noexcept;

            void Bind() const noexcept;
            static void Unbind(GLenum target) noexcept;

            [[nodiscard]] GLuint GetBuffer() const noexcept { return m_buffer; }
            [[nodiscard]] GLenum GetTarget() const noexcept { return m_target; }
            [[nodiscard]] GLsizeiptr GetSize() const noexcept { return m_size; }
            [[nodiscard]] bool IsValid() const noexcept { return m_buffer != 0; }
            explicit operator bool() const noexcept { return IsValid(); }

        protected:
            explicit Buffer(const CreateInfo& createInfo);
            void Release() noexcept;

        private:
            GLuint m_buffer = 0;
            GLenum m_target = GL_ARRAY_BUFFER;
            GLsizeiptr m_size = 0;
        };
    }
}