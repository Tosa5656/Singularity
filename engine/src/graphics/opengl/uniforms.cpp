#include "singularity/graphics/opengl/uniforms.h"
#include "singularity/utils/logger.h"

#include <stdexcept>
#include <string>

namespace Singularity
{
    namespace OpenGL
    {
        UniformBuffer::UniformBuffer(const CreateInfo& createInfo)
            : Buffer(Buffer::CreateInfo{
                  GL_UNIFORM_BUFFER,
                  createInfo.size,
                  createInfo.usage,
                  nullptr,
                  true
              }),
              m_binding(createInfo.binding),
              m_blockName(createInfo.blockName)
        {
#ifndef NDEBUG
            Utils::Logger::LogInfo("OpenGL", "Created OpenGL uniform buffer of " + std::to_string(createInfo.size) +
                " bytes at binding " + std::to_string(createInfo.binding));
#endif
        }

        void UniformBuffer::Update(const void* data, GLsizeiptr size)
        {
            if (!data)
                throw std::runtime_error("Cannot update an OpenGL uniform buffer with null data");
            if (size <= 0)
                throw std::runtime_error("Cannot update an OpenGL uniform buffer with an empty range");
            if (size > GetSize())
                throw std::runtime_error("Uniform data is larger than the OpenGL uniform buffer");

            Bind();
            glBufferSubData(GL_UNIFORM_BUFFER, 0, size, data);
        }

        void UniformBuffer::Bind() const noexcept
        {
            glBindBufferBase(GL_UNIFORM_BUFFER, m_binding, GetBuffer());
        }

        void UniformBuffer::BindToShader(GLuint shaderProgram) const
        {
            if (!shaderProgram)
                throw std::runtime_error("Cannot bind a uniform block to an invalid OpenGL shader program");
            if (m_blockName.empty())
                throw std::runtime_error("Cannot bind an OpenGL uniform block without a name");

            const GLuint blockIndex = glGetUniformBlockIndex(shaderProgram, m_blockName.c_str());
            if (blockIndex == GL_INVALID_INDEX)
                throw std::runtime_error("Uniform block '" + m_blockName + "' was not found in the OpenGL shader");

            glUniformBlockBinding(shaderProgram, blockIndex, m_binding);
        }
    }
}
