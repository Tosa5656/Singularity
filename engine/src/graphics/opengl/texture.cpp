#include "singularity/graphics/opengl/texture.h"
#include "singularity/utils/resources.h"
#include "singularity/utils/logger.h"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

namespace Singularity
{
    namespace OpenGL
    {
        namespace
        {
            struct GlTextureFormat
            {
                GLenum internalFormat = GL_RGBA8;
                GLenum format = GL_RGBA;
                GLenum type = GL_UNSIGNED_BYTE;
            };

            [[nodiscard]] GlTextureFormat ToGlTextureFormat(TextureFormat format)
            {
                switch (format)
                {
                    case TextureFormat::eR8Unorm:
                        return {GL_R8, GL_RED, GL_UNSIGNED_BYTE};
                    case TextureFormat::eR8G8B8A8Unorm:
                        return {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE};
                    case TextureFormat::eR8G8B8A8Srgb:
                        return {GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE};
                    case TextureFormat::eR16G16B16A16Sfloat:
                        return {GL_RGBA16F, GL_RGBA, GL_FLOAT};
                }

                throw std::runtime_error("Unsupported OpenGL texture format");
            }

            [[nodiscard]] GLenum ToGlTarget(TextureType type)
            {
                switch (type)
                {
                    case TextureType::e2D:
                        return GL_TEXTURE_2D;
                    case TextureType::eCube:
                        return GL_TEXTURE_CUBE_MAP;
                    case TextureType::e3D:
                        return GL_TEXTURE_3D;
                    case TextureType::e2DArray:
                        return GL_TEXTURE_2D_ARRAY;
                }

                throw std::runtime_error("Unsupported OpenGL texture type");
            }

            [[nodiscard]] GLenum ToGlWrap(TextureWrap wrap)
            {
                switch (wrap)
                {
                    case TextureWrap::eRepeat:
                        return GL_REPEAT;
                    case TextureWrap::eMirroredRepeat:
                        return GL_MIRRORED_REPEAT;
                    case TextureWrap::eClampToEdge:
                        return GL_CLAMP_TO_EDGE;
                    case TextureWrap::eClampToBorder:
                        return GL_CLAMP_TO_BORDER;
                }

                return GL_REPEAT;
            }

            [[nodiscard]] GLenum ToGlMinFilter(TextureFilter filter, TextureMipmapMode mipmapMode)
            {
                if (mipmapMode == TextureMipmapMode::eNearest)
                {
                    return filter == TextureFilter::eNearest
                        ? GL_NEAREST_MIPMAP_NEAREST
                        : GL_LINEAR_MIPMAP_NEAREST;
                }

                return filter == TextureFilter::eNearest
                    ? GL_NEAREST_MIPMAP_LINEAR
                    : GL_LINEAR_MIPMAP_LINEAR;
            }

            [[nodiscard]] GLenum ToGlMagFilter(TextureFilter filter)
            {
                return filter == TextureFilter::eNearest ? GL_NEAREST : GL_LINEAR;
            }

            [[nodiscard]] GLenum ToGlCompareOp(TextureCompareOp compareOp)
            {
                switch (compareOp)
                {
                    case TextureCompareOp::eNone:
                        return GL_NONE;
                    case TextureCompareOp::eLess:
                        return GL_LESS;
                    case TextureCompareOp::eLessOrEqual:
                        return GL_LEQUAL;
                    case TextureCompareOp::eGreater:
                        return GL_GREATER;
                    case TextureCompareOp::eGreaterOrEqual:
                        return GL_GEQUAL;
                    case TextureCompareOp::eEqual:
                        return GL_EQUAL;
                    case TextureCompareOp::eNotEqual:
                        return GL_NOTEQUAL;
                    case TextureCompareOp::eAlways:
                        return GL_ALWAYS;
                    case TextureCompareOp::eNever:
                        return GL_NEVER;
                }

                return GL_NONE;
            }

            [[nodiscard]] uint32_t MipDimension(uint32_t value, uint32_t mipLevel) noexcept
            {
                const uint32_t shifted = mipLevel >= 32 ? 0u : value >> mipLevel;
                return std::max(1u, shifted);
            }

            void CheckGlError(const char* operation)
            {
                const GLenum error = glGetError();
                if (error != GL_NO_ERROR)
                {
                    throw std::runtime_error(
                        std::string("OpenGL error while ") + operation +
                        " (0x" + std::to_string(error) + ")");
                }
            }
        }

        Sampler::Sampler(const Singularity::SamplerCreateInfo& createInfo)
        {
            glGenSamplers(1, &m_sampler);
            if (!m_sampler)
                throw std::runtime_error("Failed to generate an OpenGL sampler");

            glSamplerParameteri(m_sampler, GL_TEXTURE_MIN_FILTER,
                                ToGlMinFilter(createInfo.minFilter, createInfo.mipmapMode));
            glSamplerParameteri(m_sampler, GL_TEXTURE_MAG_FILTER,
                                ToGlMagFilter(createInfo.magFilter));
            glSamplerParameteri(m_sampler, GL_TEXTURE_WRAP_S, ToGlWrap(createInfo.wrapU));
            glSamplerParameteri(m_sampler, GL_TEXTURE_WRAP_T, ToGlWrap(createInfo.wrapV));
            glSamplerParameteri(m_sampler, GL_TEXTURE_WRAP_R, ToGlWrap(createInfo.wrapW));
            glSamplerParameterf(m_sampler, GL_TEXTURE_MIN_LOD, createInfo.minLod);
            glSamplerParameterf(m_sampler, GL_TEXTURE_MAX_LOD, createInfo.maxLod);

            const GLenum compareOp = ToGlCompareOp(createInfo.compareOp);
            glSamplerParameteri(m_sampler, GL_TEXTURE_COMPARE_MODE,
                                compareOp == GL_NONE ? GL_NONE : GL_COMPARE_REF_TO_TEXTURE);
            glSamplerParameteri(m_sampler, GL_TEXTURE_COMPARE_FUNC,
                                compareOp == GL_NONE ? GL_LEQUAL : compareOp);

            if (createInfo.maxAnisotropy > 1.0f &&
                (GLAD_GL_ARB_texture_filter_anisotropic || GLAD_GL_EXT_texture_filter_anisotropic))
            {
                GLfloat maximumAnisotropy = 1.0f;
                glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &maximumAnisotropy);
                const float anisotropy = std::clamp(
                    createInfo.maxAnisotropy, 1.0f, maximumAnisotropy);
                glSamplerParameterf(m_sampler, GL_TEXTURE_MAX_ANISOTROPY, anisotropy);
            }

            CheckGlError("creating an OpenGL sampler");

#ifndef NDEBUG
            Utils::Logger::LogInfo("OpenGL", "Created OpenGL sampler");
#endif
        }

        Sampler::~Sampler()
        {
            Release();
        }

        Sampler::Sampler(Sampler&& other) noexcept
            : m_sampler(other.m_sampler)
        {
            other.m_sampler = 0;
        }

        Sampler& Sampler::operator=(Sampler&& other) noexcept
        {
            if (this != &other)
            {
                Release();
                m_sampler = other.m_sampler;
                other.m_sampler = 0;
            }

            return *this;
        }

        void Sampler::Bind(uint32_t unit) const noexcept
        {
            glBindSampler(unit, m_sampler);
        }

        void Sampler::Unbind(uint32_t unit) noexcept
        {
            glBindSampler(unit, 0);
        }

        void Sampler::Release() noexcept
        {
            if (m_sampler)
                glDeleteSamplers(1, &m_sampler);

            m_sampler = 0;
        }

        Texture::Texture(const Singularity::TextureCreateInfo& createInfo)
        {
            Create(createInfo);
        }

        Texture::Texture(
            const std::string& filePath,
            TextureFormat format,
            bool generateMipmaps)
            : Texture(Utils::ResourceManager::LoadTexture(filePath), format, generateMipmaps) {}

        Texture::Texture(
            const Singularity::TextureData& data,
            TextureFormat format,
            bool generateMipmaps)
            : Texture(Singularity::TextureCreateInfo::FromData(data, format, generateMipmaps)) {}

        Texture::~Texture()
        {
            Release();
        }

        Texture::Texture(Texture&& other) noexcept
            : m_texture(other.m_texture),
              m_target(other.m_target),
              m_type(other.m_type),
              m_format(other.m_format),
              m_width(other.m_width),
              m_height(other.m_height),
              m_depth(other.m_depth),
              m_arrayLayers(other.m_arrayLayers),
              m_mipLevels(other.m_mipLevels)
        {
            other.m_texture = 0;
            other.m_target = GL_TEXTURE_2D;
            other.m_type = TextureType::e2D;
            other.m_format = TextureFormat::eR8G8B8A8Srgb;
            other.m_width = 0;
            other.m_height = 0;
            other.m_depth = 1;
            other.m_arrayLayers = 1;
            other.m_mipLevels = 1;
        }

        Texture& Texture::operator=(Texture&& other) noexcept
        {
            if (this != &other)
            {
                Release();

                m_texture = other.m_texture;
                m_target = other.m_target;
                m_type = other.m_type;
                m_format = other.m_format;
                m_width = other.m_width;
                m_height = other.m_height;
                m_depth = other.m_depth;
                m_arrayLayers = other.m_arrayLayers;
                m_mipLevels = other.m_mipLevels;

                other.m_texture = 0;
                other.m_target = GL_TEXTURE_2D;
                other.m_type = TextureType::e2D;
                other.m_format = TextureFormat::eR8G8B8A8Srgb;
                other.m_width = 0;
                other.m_height = 0;
                other.m_depth = 1;
                other.m_arrayLayers = 1;
                other.m_mipLevels = 1;
            }

            return *this;
        }

        void Texture::Create(const Singularity::TextureCreateInfo& createInfo)
        {
            ValidateTextureCreateInfo(createInfo);
            if (createInfo.generateMipmaps && createInfo.subresources.empty())
                throw std::runtime_error("Cannot generate mipmaps for a texture without pixel data");

            m_type = createInfo.type;
            m_format = createInfo.format;
            m_width = createInfo.width;
            m_height = createInfo.height;
            m_depth = createInfo.depth;
            m_arrayLayers = createInfo.arrayLayers;
            m_mipLevels = createInfo.generateMipmaps && createInfo.mipLevels <= 1
                ? CalculateMipLevelCount(createInfo.width, createInfo.height, createInfo.depth)
                : createInfo.mipLevels;

            m_target = ToGlTarget(m_type);
            const GlTextureFormat glFormat = ToGlTextureFormat(m_format);

            glGenTextures(1, &m_texture);
            if (!m_texture)
                throw std::runtime_error("Failed to generate an OpenGL texture");

            glBindTexture(m_target, m_texture);

            if (m_type == TextureType::e2D || m_type == TextureType::eCube)
            {
                glTexStorage2D(
                    m_target, static_cast<GLsizei>(m_mipLevels), glFormat.internalFormat,
                    static_cast<GLsizei>(m_width), static_cast<GLsizei>(m_height));
            }
            else
            {
                const uint32_t storageDepth = m_type == TextureType::e3D ? m_depth : m_arrayLayers;
                glTexStorage3D(
                    m_target, static_cast<GLsizei>(m_mipLevels), glFormat.internalFormat,
                    static_cast<GLsizei>(m_width), static_cast<GLsizei>(m_height),
                    static_cast<GLsizei>(storageDepth));
            }

            glTexParameteri(m_target, GL_TEXTURE_MIN_FILTER, m_mipLevels > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
            glTexParameteri(m_target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(m_target, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(m_target, GL_TEXTURE_WRAP_T, GL_REPEAT);
            glTexParameteri(m_target, GL_TEXTURE_WRAP_R, GL_REPEAT);
            glTexParameteri(m_target, GL_TEXTURE_MAX_LEVEL, static_cast<GLint>(m_mipLevels - 1));

            Upload(createInfo);

            if (createInfo.generateMipmaps && m_mipLevels > 1)
                glGenerateMipmap(m_target);

            CheckGlError("creating an OpenGL texture");

            glBindTexture(m_target, 0);

#ifndef NDEBUG
            Utils::Logger::LogInfo("OpenGL", "Created OpenGL " + std::to_string(static_cast<int>(m_width)) + "x" +
                std::to_string(static_cast<int>(m_height)) + " texture with " +
                std::to_string(m_mipLevels) + " mip level(s)");
#endif
        }

        void Texture::Upload(const Singularity::TextureCreateInfo& createInfo)
        {
            const GlTextureFormat glFormat = ToGlTextureFormat(m_format);
            const uint32_t bytesPerPixel = GetTextureFormatBytesPerPixel(m_format);

            GLint previousAlignment = 4;
            GLint previousRowLength = 0;
            glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousAlignment);
            glGetIntegerv(GL_UNPACK_ROW_LENGTH, &previousRowLength);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

            for (const TextureSubresource& subresource : createInfo.subresources)
            {
                const uint32_t mipWidth = MipDimension(m_width, subresource.mipLevel);
                const uint32_t mipHeight = MipDimension(m_height, subresource.mipLevel);
                const uint32_t mipDepth = MipDimension(m_depth, subresource.mipLevel);
                const uint32_t width = subresource.width != 0 ? subresource.width : mipWidth;
                const uint32_t height = subresource.height != 0 ? subresource.height : mipHeight;
                const uint32_t depth = subresource.depth != 0
                    ? subresource.depth
                    : (m_type == TextureType::e3D ? mipDepth : 1);

                if (subresource.rowPitch != 0)
                {
                    if (subresource.rowPitch % bytesPerPixel != 0)
                    {
                        glPixelStorei(GL_UNPACK_ALIGNMENT, previousAlignment);
                        glPixelStorei(GL_UNPACK_ROW_LENGTH, previousRowLength);
                        throw std::runtime_error("Texture row pitch is not a multiple of the pixel size");
                    }

                    glPixelStorei(GL_UNPACK_ROW_LENGTH,
                                  static_cast<GLint>(subresource.rowPitch / bytesPerPixel));
                }
                else
                {
                    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
                }

                switch (m_type)
                {
                    case TextureType::e2D:
                        glTexSubImage2D(
                            GL_TEXTURE_2D, static_cast<GLint>(subresource.mipLevel), 0, 0,
                            static_cast<GLsizei>(width), static_cast<GLsizei>(height),
                            glFormat.format, glFormat.type, subresource.pixels);
                        break;

                    case TextureType::eCube:
                        if (subresource.arrayLayer >= 6)
                        {
                            glPixelStorei(GL_UNPACK_ALIGNMENT, previousAlignment);
                            glPixelStorei(GL_UNPACK_ROW_LENGTH, previousRowLength);
                            throw std::runtime_error("Cube texture face index is out of range");
                        }

                        glTexSubImage2D(
                            GL_TEXTURE_CUBE_MAP_POSITIVE_X + static_cast<GLenum>(subresource.arrayLayer),
                            static_cast<GLint>(subresource.mipLevel), 0, 0,
                            static_cast<GLsizei>(width), static_cast<GLsizei>(height),
                            glFormat.format, glFormat.type, subresource.pixels);
                        break;

                    case TextureType::e2DArray:
                        glTexSubImage3D(
                            GL_TEXTURE_2D_ARRAY, static_cast<GLint>(subresource.mipLevel), 0, 0,
                            static_cast<GLint>(subresource.arrayLayer),
                            static_cast<GLsizei>(width), static_cast<GLsizei>(height), 1,
                            glFormat.format, glFormat.type, subresource.pixels);
                        break;

                    case TextureType::e3D:
                        glTexSubImage3D(
                            GL_TEXTURE_3D, static_cast<GLint>(subresource.mipLevel), 0, 0, 0,
                            static_cast<GLsizei>(width), static_cast<GLsizei>(height),
                            static_cast<GLsizei>(depth),
                            glFormat.format, glFormat.type, subresource.pixels);
                        break;
                }
            }

            glPixelStorei(GL_UNPACK_ALIGNMENT, previousAlignment);
            glPixelStorei(GL_UNPACK_ROW_LENGTH, previousRowLength);
        }

        void Texture::Bind(uint32_t unit) const noexcept
        {
            glActiveTexture(GL_TEXTURE0 + unit);
            glBindTexture(m_target, m_texture);
        }

        void Texture::Bind(uint32_t unit, const Sampler& sampler) const noexcept
        {
            Bind(unit);
            sampler.Bind(unit);
        }

        void Texture::Unbind(uint32_t unit) const noexcept
        {
            Unbind(unit, m_target);
        }

        void Texture::Unbind(uint32_t unit, GLenum target) noexcept
        {
            glActiveTexture(GL_TEXTURE0 + unit);
            glBindTexture(target, 0);
        }

        void Texture::Release() noexcept
        {
            if (m_texture)
                glDeleteTextures(1, &m_texture);

            m_texture = 0;
            m_target = GL_TEXTURE_2D;
            m_type = TextureType::e2D;
            m_format = TextureFormat::eR8G8B8A8Srgb;
            m_width = 0;
            m_height = 0;
            m_depth = 1;
            m_arrayLayers = 1;
            m_mipLevels = 1;
        }
    }
}
