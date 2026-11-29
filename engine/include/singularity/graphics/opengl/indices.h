#pragma once

#ifndef SINGULARITY_ENABLE_OPENGL
#error "OpenGL not enabled in CMake!"
#endif

#include <glad/gl.h>
#include <singularitylib_export.h>
#include "buffer.h"

#include <cstdint>
#include <vector>

namespace Singularity
{
    namespace OpenGL
    {
        class SINGULARITY_EXPORT IndexBuffer : public Buffer
        {
        public:
            IndexBuffer() noexcept = default;
            explicit IndexBuffer(std::vector<uint32_t> indices);
            ~IndexBuffer() override;

            IndexBuffer(const IndexBuffer&) = delete;
            IndexBuffer& operator=(const IndexBuffer&) = delete;
            IndexBuffer(IndexBuffer&& other) noexcept;
            IndexBuffer& operator=(IndexBuffer&& other) noexcept;

            [[nodiscard]] GLsizei GetIndicesCount() const noexcept { return m_indicesCount; }
        private:
            GLsizei m_indicesCount = 0;
            std::vector<uint32_t> m_indices;
        };
    }
}
