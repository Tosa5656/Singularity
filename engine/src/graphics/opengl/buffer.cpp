#include "singularity/graphics/opengl/buffer.h"
#include "singularity/utils/logger.h"

#include <stdexcept>
#include <string>

namespace Singularity
{
    namespace OpenGL
    {
        Buffer::Buffer(const CreateInfo& createInfo)
            : m_target(createInfo.target),
              m_size(createInfo.size)
        {
            if (m_size <= 0)
                throw std::runtime_error("Cannot create an empty OpenGL buffer");
            if (!createInfo.initialData && !createInfo.allocateStorageOnly)
                throw std::runtime_error("Cannot create an OpenGL buffer without initial data");

            glGenBuffers(1, &m_buffer);
            if (!m_buffer)
                throw std::runtime_error("Failed to generate an OpenGL buffer");

            glBindBuffer(m_target, m_buffer);
            glBufferData(m_target, m_size, createInfo.initialData, createInfo.usage);
            Unbind(m_target);

#ifndef NDEBUG
            Utils::Logger::LogInfo("OpenGL", "Created OpenGL buffer of " + std::to_string(m_size) + " bytes");
#endif
        }

        Buffer::~Buffer()
        {
            Release();
        }

        Buffer::Buffer(Buffer&& other) noexcept
            : m_buffer(other.m_buffer),
              m_target(other.m_target),
              m_size(other.m_size)
        {
            other.m_buffer = 0;
            other.m_target = GL_ARRAY_BUFFER;
            other.m_size = 0;
        }

        Buffer& Buffer::operator=(Buffer&& other) noexcept
        {
            if (this != &other)
            {
                Release();

                m_buffer = other.m_buffer;
                m_target = other.m_target;
                m_size = other.m_size;

                other.m_buffer = 0;
                other.m_target = GL_ARRAY_BUFFER;
                other.m_size = 0;
            }

            return *this;
        }

        void Buffer::Bind() const noexcept
        {
            glBindBuffer(m_target, m_buffer);
        }

        void Buffer::Unbind(GLenum target) noexcept
        {
            glBindBuffer(target, 0);
        }

        void Buffer::Release() noexcept
        {
            if (m_buffer)
                glDeleteBuffers(1, &m_buffer);

            m_buffer = 0;
            m_target = GL_ARRAY_BUFFER;
            m_size = 0;
        }
    }
}