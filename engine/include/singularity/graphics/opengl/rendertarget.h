#pragma once

#ifndef SINGULARITY_ENABLE_OPENGL
#error "OpenGL not enabled in CMake!"
#endif

#include <glad/gl.h>
#include <singularitylib_export.h>

#include "../texture.h"
#include "texture.h"

#include <cstdint>
#include <string>

namespace Singularity
{
    namespace OpenGL
    {
        class SINGULARITY_EXPORT RenderTarget
        {
        public:
            RenderTarget() noexcept = default;
            ~RenderTarget();

            RenderTarget(const RenderTarget&) = delete;
            RenderTarget& operator=(const RenderTarget&) = delete;
            RenderTarget(RenderTarget&& other) noexcept;
            RenderTarget& operator=(RenderTarget&& other) noexcept;

            bool Create(uint32_t width,
                        uint32_t height,
                        TextureFormat colorFormat,
                        bool depth,
                        const std::string& debugName);
            void Destroy();

            void Bind() const noexcept;
            void Unbind() const noexcept;

            [[nodiscard]] uint32_t GetWidth() const noexcept { return m_width; }
            [[nodiscard]] uint32_t GetHeight() const noexcept { return m_height; }
            [[nodiscard]] bool IsValid() const noexcept { return m_fbo != 0; }
            [[nodiscard]] void* GetTextureId() const noexcept;
            [[nodiscard]] uint64_t GetTextureHandle() const noexcept;

        private:
            GLuint m_fbo = 0;
            GLuint m_depthTexture = 0;
            Texture m_colorTexture;
            void* m_context = nullptr;
            uint32_t m_width = 0;
            uint32_t m_height = 0;
        };
    }
}