#include "singularity/graphics/opengl/rendertarget.h"

#include "singularity/utils/logger.h"

#include <SDL3/SDL.h>

#include <stdexcept>
#include <string>
#include <utility>

namespace Singularity
{
    namespace OpenGL
    {
        RenderTarget::~RenderTarget()
        {
            Destroy();
        }

        RenderTarget::RenderTarget(RenderTarget&& other) noexcept
            : m_fbo(other.m_fbo)
            , m_depthTexture(other.m_depthTexture)
            , m_colorTexture(std::move(other.m_colorTexture))
            , m_context(other.m_context)
            , m_width(other.m_width)
            , m_height(other.m_height)
        {
            other.m_fbo = 0;
            other.m_depthTexture = 0;
            other.m_context = nullptr;
            other.m_width = 0;
            other.m_height = 0;
        }

        RenderTarget& RenderTarget::operator=(RenderTarget&& other) noexcept
        {
            if (this != &other)
            {
                Destroy();

                m_fbo = other.m_fbo;
                m_depthTexture = other.m_depthTexture;
                m_colorTexture = std::move(other.m_colorTexture);
                m_context = other.m_context;
                m_width = other.m_width;
                m_height = other.m_height;

                other.m_fbo = 0;
                other.m_depthTexture = 0;
                other.m_context = nullptr;
                other.m_width = 0;
                other.m_height = 0;
            }

            return *this;
        }

        bool RenderTarget::Create(uint32_t width,
                                  uint32_t height,
                                  TextureFormat colorFormat,
                                  bool depth,
                                  const std::string& debugName)
        {
            Destroy();

            if (width == 0 || height == 0)
                return false;

            void* currentContext = SDL_GL_GetCurrentContext();
            if (!currentContext)
                throw std::runtime_error("Cannot create an OpenGL render target without a current GL context");

            m_context = currentContext;

            TextureCreateInfo colorInfo;
            colorInfo.type = TextureType::e2D;
            colorInfo.format = colorFormat;
            colorInfo.width = width;
            colorInfo.height = height;
            colorInfo.usage = TextureUsage::eRenderTarget | TextureUsage::eSampled;
            colorInfo.debugName = debugName.empty() ? "RenderTarget color" : debugName;
            m_colorTexture = Texture(colorInfo);

            if (depth)
            {
                glGenTextures(1, &m_depthTexture);
                glBindTexture(GL_TEXTURE_2D, m_depthTexture);
                glTexStorage2D(
                    GL_TEXTURE_2D,
                    1,
                    GL_DEPTH_COMPONENT24,
                    static_cast<GLsizei>(width),
                    static_cast<GLsizei>(height));
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glBindTexture(GL_TEXTURE_2D, 0);
            }

            glGenFramebuffers(1, &m_fbo);
            glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
            glFramebufferTexture2D(
                GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_colorTexture.GetTexture(), 0);
            if (m_depthTexture != 0)
            {
                glFramebufferTexture2D(
                    GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_depthTexture, 0);
            }

            const GLenum drawBuffer = GL_COLOR_ATTACHMENT0;
            glDrawBuffers(1, &drawBuffer);

            const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);

            if (status != GL_FRAMEBUFFER_COMPLETE)
            {
                Utils::Logger::LogError(
                    "OpenGL",
                    "Render target framebuffer is not complete (status " + std::to_string(status) + ")",
                    Utils::LoggerErrorType::NonCritical);
                Destroy();
                return false;
            }

            m_width = width;
            m_height = height;

#ifndef NDEBUG
            Utils::Logger::LogInfo(
                "OpenGL",
                "Created OpenGL render target " + std::to_string(m_width) + "x" + std::to_string(m_height) +
                    " (" + (debugName.empty() ? "unnamed" : debugName) + ", depth texture: " +
                    (depth ? "yes" : "no") + ")");
#endif
            return true;
        }

        void RenderTarget::Destroy()
        {
            const bool hasObjects =
                m_fbo != 0 || m_depthTexture != 0 || m_colorTexture.IsValid();
            if (!hasObjects)
            {
                m_width = 0;
                m_height = 0;
                m_context = nullptr;
                return;
            }

            void* currentContext = SDL_GL_GetCurrentContext();
            if (!currentContext || (m_context && currentContext != m_context))
            {
                Utils::Logger::LogWarning(
                    "OpenGL",
                    "Render target GPU objects were not released because their GL context is not current; "
                    "they are freed together with the context");
                return;
            }

            if (m_fbo != 0)
            {
                glDeleteFramebuffers(1, &m_fbo);
                m_fbo = 0;
            }
            if (m_depthTexture != 0)
            {
                glDeleteTextures(1, &m_depthTexture);
                m_depthTexture = 0;
            }

            m_colorTexture = Texture();
            m_context = nullptr;
            m_width = 0;
            m_height = 0;
        }

        void RenderTarget::Bind() const noexcept
        {
            glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
            glViewport(
                0, 0, static_cast<GLsizei>(m_width), static_cast<GLsizei>(m_height));
        }

        void RenderTarget::Unbind() const noexcept
        {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }

        void* RenderTarget::GetTextureId() const noexcept
        {
            return reinterpret_cast<void*>(static_cast<uintptr_t>(m_colorTexture.GetTexture()));
        }

        uint64_t RenderTarget::GetTextureHandle() const noexcept
        {
            return static_cast<uint64_t>(m_colorTexture.GetTexture());
        }
    }
}