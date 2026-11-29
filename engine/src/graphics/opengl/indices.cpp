#include "singularity/graphics/opengl/indices.h"

#include <stdexcept>
#include <utility>
#include <vector>

namespace Singularity
{
    namespace OpenGL
    {
        namespace
        {
            Buffer::CreateInfo MakeIndexBufferCreateInfo(const std::vector<uint32_t>& indices)
            {
                if (indices.empty())
                    throw std::runtime_error("Cannot create an OpenGL index buffer without indices");

                return Buffer::CreateInfo{
                    GL_ELEMENT_ARRAY_BUFFER,
                    static_cast<GLsizeiptr>(sizeof(uint32_t) * indices.size()),
                    GL_STATIC_DRAW,
                    indices.data()
                };
            }
        }

        IndexBuffer::IndexBuffer(std::vector<uint32_t> indices)
            : Buffer(MakeIndexBufferCreateInfo(indices)),
              m_indicesCount(static_cast<GLsizei>(indices.size())),
              m_indices(std::move(indices)) {}

        IndexBuffer::~IndexBuffer() = default;

        IndexBuffer::IndexBuffer(IndexBuffer&& other) noexcept
            : Buffer(std::move(other)),
              m_indicesCount(other.m_indicesCount),
              m_indices(std::move(other.m_indices))
        {
            other.m_indicesCount = 0;
        }

        IndexBuffer& IndexBuffer::operator=(IndexBuffer&& other) noexcept
        {
            if (this != &other)
            {
                Buffer::operator=(std::move(other));

                m_indicesCount = other.m_indicesCount;
                m_indices = std::move(other.m_indices);

                other.m_indicesCount = 0;
            }

            return *this;
        }
    }
}