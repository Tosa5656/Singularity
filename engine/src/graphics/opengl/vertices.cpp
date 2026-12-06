#include "singularity/graphics/vertices.h"
#include "singularity/utils/logger.h"

#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Singularity
{
    namespace OpenGL
    {
        namespace
        {
            Buffer::CreateInfo MakeVertexBufferCreateInfo(const std::vector<Vertex>& vertices)
            {
                if (vertices.empty())
                    throw std::runtime_error("Cannot create an OpenGL vertex buffer without vertices");

                return Buffer::CreateInfo{
                    GL_ARRAY_BUFFER,
                    static_cast<GLsizeiptr>(sizeof(Vertex) * vertices.size()),
                    GL_STATIC_DRAW,
                    vertices.data()
                };
            }
        }

        VertexBuffer::VertexBuffer(std::vector<Vertex> vertices)
            : Buffer(MakeVertexBufferCreateInfo(vertices)),
              m_vertices(std::move(vertices))
        {
            glGenVertexArrays(1, &m_VAO);
            if (!m_VAO)
            {
                Release();
                throw std::runtime_error("Failed to generate an OpenGL vertex array");
            }

            m_vertexCount = static_cast<GLsizei>(m_vertices.size());

            glBindVertexArray(m_VAO);
            Bind();

            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                                  reinterpret_cast<const void*>(offsetof(Vertex, position)));
            glEnableVertexAttribArray(0);

            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                                  reinterpret_cast<const void*>(offsetof(Vertex, color)));
            glEnableVertexAttribArray(1);

            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                                  reinterpret_cast<const void*>(offsetof(Vertex, uv)));
            glEnableVertexAttribArray(2);

            glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                                  reinterpret_cast<const void*>(offsetof(Vertex, normal)));
            glEnableVertexAttribArray(3);

            glBindVertexArray(0);
            Unbind(GetTarget());

#ifndef NDEBUG
            Utils::Logger::LogInfo("OpenGL", "Created OpenGL vertex buffer with " + std::to_string(m_vertexCount) + " vertices");
#endif
        }

        VertexBuffer::~VertexBuffer()
        {
            ReleaseVertexArray();
        }

        VertexBuffer::VertexBuffer(VertexBuffer&& other) noexcept
            : Buffer(std::move(other)),
              m_VAO(other.m_VAO),
              m_vertexCount(other.m_vertexCount),
              m_vertices(std::move(other.m_vertices))
        {
            other.m_VAO = 0;
            other.m_vertexCount = 0;
        }

        VertexBuffer& VertexBuffer::operator=(VertexBuffer&& other) noexcept
        {
            if (this != &other)
            {
                ReleaseVertexArray();
                Buffer::operator=(std::move(other));

                m_VAO = other.m_VAO;
                m_vertexCount = other.m_vertexCount;
                m_vertices = std::move(other.m_vertices);

                other.m_VAO = 0;
                other.m_vertexCount = 0;
            }

            return *this;
        }

        void VertexBuffer::BindVertexArray() const noexcept
        {
            glBindVertexArray(m_VAO);
        }

        void VertexBuffer::UnbindVertexArray() noexcept
        {
            glBindVertexArray(0);
        }

        void VertexBuffer::ReleaseVertexArray() noexcept
        {
            if (m_VAO)
                glDeleteVertexArrays(1, &m_VAO);

            m_VAO = 0;
            m_vertexCount = 0;
        }
    }
}