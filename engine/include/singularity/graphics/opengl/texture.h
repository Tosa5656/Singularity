#pragma once

#ifndef SINGULARITY_ENABLE_OPENGL
#error "OpenGL not enabled in CMake!"
#endif

#include <glad/gl.h>
#include <singularitylib_export.h>

#include "../texture.h"

#include <cstdint>
#include <string>

namespace Singularity
{
    namespace OpenGL
    {
        class SINGULARITY_EXPORT Sampler
        {
        public:
            Sampler() noexcept = default;
            explicit Sampler(const Singularity::SamplerCreateInfo& createInfo);
            ~Sampler();

            Sampler(const Sampler&) = delete;
            Sampler& operator=(const Sampler&) = delete;
            Sampler(Sampler&& other) noexcept;
            Sampler& operator=(Sampler&& other) noexcept;

            void Bind(uint32_t unit) const noexcept;
            static void Unbind(uint32_t unit) noexcept;

            [[nodiscard]] GLuint GetSampler() const noexcept { return m_sampler; }
            [[nodiscard]] bool IsValid() const noexcept { return m_sampler != 0; }
            explicit operator bool() const noexcept { return IsValid(); }

        private:
            void Release() noexcept;

            GLuint m_sampler = 0;
        };

        class SINGULARITY_EXPORT Texture
        {
        public:
            Texture() noexcept = default;
            explicit Texture(const Singularity::TextureCreateInfo& createInfo);
            explicit Texture(const std::string& filePath,
                             TextureFormat format = TextureFormat::eR8G8B8A8Srgb,
                             bool generateMipmaps = true);
            Texture(const Singularity::TextureData& data,
                    TextureFormat format = TextureFormat::eR8G8B8A8Srgb,
                    bool generateMipmaps = true);
            ~Texture();

            Texture(const Texture&) = delete;
            Texture& operator=(const Texture&) = delete;
            Texture(Texture&& other) noexcept;
            Texture& operator=(Texture&& other) noexcept;

            void Bind(uint32_t unit) const noexcept;
            void Bind(uint32_t unit, const Sampler& sampler) const noexcept;
            void Unbind(uint32_t unit) const noexcept;
            static void Unbind(uint32_t unit, GLenum target) noexcept;

            [[nodiscard]] GLuint GetTexture() const noexcept { return m_texture; }
            [[nodiscard]] GLenum GetTarget() const noexcept { return m_target; }
            [[nodiscard]] TextureType GetType() const noexcept { return m_type; }
            [[nodiscard]] TextureFormat GetFormat() const noexcept { return m_format; }
            [[nodiscard]] uint32_t GetWidth() const noexcept { return m_width; }
            [[nodiscard]] uint32_t GetHeight() const noexcept { return m_height; }
            [[nodiscard]] uint32_t GetDepth() const noexcept { return m_depth; }
            [[nodiscard]] uint32_t GetArrayLayers() const noexcept { return m_arrayLayers; }
            [[nodiscard]] uint32_t GetMipLevels() const noexcept { return m_mipLevels; }
            [[nodiscard]] bool IsValid() const noexcept { return m_texture != 0; }
            explicit operator bool() const noexcept { return IsValid(); }

        private:
            void Create(const Singularity::TextureCreateInfo& createInfo);
            void Upload(const Singularity::TextureCreateInfo& createInfo);
            void Release() noexcept;

            GLuint m_texture = 0;
            GLenum m_target = GL_TEXTURE_2D;
            TextureType m_type = TextureType::e2D;
            TextureFormat m_format = TextureFormat::eR8G8B8A8Srgb;
            uint32_t m_width = 0;
            uint32_t m_height = 0;
            uint32_t m_depth = 1;
            uint32_t m_arrayLayers = 1;
            uint32_t m_mipLevels = 1;
        };
    }
}
