#include "singularity/graphics/rendertarget.h"

#include <exception>
#include <utility>

#include "singularity/utils/logger.h"

#ifdef SINGULARITY_ENABLE_OPENGL
#include "singularity/graphics/opengl/rendertarget.h"
#endif
#ifdef SINGULARITY_ENABLE_VULKAN
#include "singularity/graphics/vulkan/rendertarget.h"
#endif

namespace Singularity
{
    namespace
    {
        enum class RenderTargetBackend
        {
            None,
            OpenGl,
            Vulkan
        };
    }

    struct RenderTarget::Impl
    {
        RenderTargetCreateInfo info;
        uint32_t pendingWidth = 0;
        uint32_t pendingHeight = 0;
        uint32_t failedWidth = 0;
        uint32_t failedHeight = 0;
        RenderTargetBackend backend = RenderTargetBackend::None;
        bool created = false;
        bool warnedNoSize = false;
        bool warnedBackendMismatch = false;
        bool warnedCreateFailure = false;

#ifdef SINGULARITY_ENABLE_OPENGL
        std::unique_ptr<OpenGL::RenderTarget> openGl;
#endif
#ifdef SINGULARITY_ENABLE_VULKAN
        std::unique_ptr<Vulkan::RenderTarget> vulkan;
#endif
    };

    RenderTarget::RenderTarget(const RenderTargetCreateInfo& createInfo)
        : m_impl(std::make_unique<Impl>())
    {
        m_impl->info = createInfo;
        m_impl->pendingWidth = createInfo.width;
        m_impl->pendingHeight = createInfo.height;
    }

    RenderTarget::~RenderTarget()
    {
        Destroy();
    }

    RenderTarget::RenderTarget(RenderTarget&&) noexcept = default;
    RenderTarget& RenderTarget::operator=(RenderTarget&&) noexcept = default;

    void RenderTarget::Resize(uint32_t width, uint32_t height)
    {
        if (!m_impl)
            return;
        if (width == m_impl->pendingWidth && height == m_impl->pendingHeight)
            return;

        m_impl->pendingWidth = width;
        m_impl->pendingHeight = height;
    }

    void RenderTarget::Destroy()
    {
        if (!m_impl)
            return;

#ifdef SINGULARITY_ENABLE_OPENGL
        if (m_impl->openGl)
            m_impl->openGl->Destroy();
#endif
#ifdef SINGULARITY_ENABLE_VULKAN
        if (m_impl->vulkan)
            m_impl->vulkan->Destroy();
#endif

        m_impl->created = false;
        m_impl->backend = RenderTargetBackend::None;
        m_impl->failedWidth = 0;
        m_impl->failedHeight = 0;
        m_impl->warnedCreateFailure = false;
    }

    bool RenderTarget::EnsureOpenGLCreated()
    {
#ifndef SINGULARITY_ENABLE_OPENGL
        return false;
#else
        if (!m_impl)
            return false;

        if (m_impl->backend == RenderTargetBackend::Vulkan)
        {
            if (!m_impl->warnedBackendMismatch)
            {
                Utils::Logger::LogWarning(
                    "RenderTarget",
                    "Render target '" + m_impl->info.debugName +
                        "' is already created for Vulkan and cannot be used by an OpenGL pipeline");
                m_impl->warnedBackendMismatch = true;
            }
            return false;
        }

        if (m_impl->pendingWidth == 0 || m_impl->pendingHeight == 0)
        {
            if (!m_impl->warnedNoSize)
            {
                Utils::Logger::LogWarning(
                    "RenderTarget",
                    "Render target '" + m_impl->info.debugName + "' has no size yet");
                m_impl->warnedNoSize = true;
            }
            return false;
        }

        if (m_impl->created && m_impl->openGl &&
            m_impl->openGl->GetWidth() == m_impl->pendingWidth &&
            m_impl->openGl->GetHeight() == m_impl->pendingHeight)
        {
            return true;
        }

        if (!m_impl->created &&
            m_impl->failedWidth == m_impl->pendingWidth &&
            m_impl->failedHeight == m_impl->pendingHeight)
        {
            return false;
        }

        if (!m_impl->openGl)
            m_impl->openGl = std::make_unique<OpenGL::RenderTarget>();

        try
        {
            if (m_impl->openGl->Create(
                    m_impl->pendingWidth,
                    m_impl->pendingHeight,
                    m_impl->info.colorFormat,
                    m_impl->info.depth,
                    m_impl->info.debugName))
            {
                m_impl->created = true;
                m_impl->backend = RenderTargetBackend::OpenGl;
                m_impl->failedWidth = 0;
                m_impl->failedHeight = 0;
                m_impl->warnedNoSize = false;
                m_impl->warnedCreateFailure = false;
                m_impl->warnedBackendMismatch = false;
                return true;
            }

            m_impl->created = false;
            m_impl->failedWidth = m_impl->pendingWidth;
            m_impl->failedHeight = m_impl->pendingHeight;
            if (!m_impl->warnedCreateFailure)
            {
                Utils::Logger::LogWarning(
                    "RenderTarget",
                    "Render target '" + m_impl->info.debugName +
                        "' could not be created; rendering falls back to the window");
                m_impl->warnedCreateFailure = true;
            }
            return false;
        }
        catch (const std::exception& exception)
        {
            m_impl->created = false;
            m_impl->failedWidth = m_impl->pendingWidth;
            m_impl->failedHeight = m_impl->pendingHeight;
            if (!m_impl->warnedCreateFailure)
            {
                Utils::Logger::LogError(
                    "RenderTarget",
                    "Failed to create render target '" + m_impl->info.debugName +
                        "': " + exception.what(),
                    Utils::LoggerErrorType::NonCritical);
                m_impl->warnedCreateFailure = true;
            }
            return false;
        }
#endif
    }

    bool RenderTarget::EnsureVulkanCreated(const RenderTargetVulkanContext& context)
    {
#ifndef SINGULARITY_ENABLE_VULKAN
        (void)context;
        return false;
#else
        if (!m_impl)
            return false;

        if (m_impl->backend == RenderTargetBackend::OpenGl)
        {
            if (!m_impl->warnedBackendMismatch)
            {
                Utils::Logger::LogWarning(
                    "RenderTarget",
                    "Render target '" + m_impl->info.debugName +
                        "' is already created for OpenGL and cannot be used by a Vulkan pipeline");
                m_impl->warnedBackendMismatch = true;
            }
            return false;
        }

        if (m_impl->pendingWidth == 0 || m_impl->pendingHeight == 0)
        {
            if (!m_impl->warnedNoSize)
            {
                Utils::Logger::LogWarning(
                    "RenderTarget",
                    "Render target '" + m_impl->info.debugName + "' has no size yet");
                m_impl->warnedNoSize = true;
            }
            return false;
        }

        if (m_impl->created && m_impl->vulkan &&
            m_impl->vulkan->GetWidth() == m_impl->pendingWidth &&
            m_impl->vulkan->GetHeight() == m_impl->pendingHeight)
        {
            return true;
        }

        if (!m_impl->created &&
            m_impl->failedWidth == m_impl->pendingWidth &&
            m_impl->failedHeight == m_impl->pendingHeight)
        {
            return false;
        }

        if (!context.device || !context.allocator || !context.physicalDevice)
            return false;

        if (!m_impl->vulkan)
            m_impl->vulkan = std::make_unique<Vulkan::RenderTarget>();

        Vulkan::RenderTarget::Context backendContext;
        backendContext.device = static_cast<Vulkan::Device*>(context.device);
        backendContext.allocator = static_cast<Vulkan::Allocator*>(context.allocator);
        backendContext.physicalDevice =
            static_cast<const vk::raii::PhysicalDevice*>(context.physicalDevice);
        backendContext.depthFormat = static_cast<vk::Format>(context.depthFormat);

        try
        {
            if (m_impl->vulkan->Create(
                    m_impl->pendingWidth,
                    m_impl->pendingHeight,
                    m_impl->info.colorFormat,
                    m_impl->info.depth,
                    backendContext,
                    m_impl->info.debugName))
            {
                m_impl->created = true;
                m_impl->backend = RenderTargetBackend::Vulkan;
                m_impl->failedWidth = 0;
                m_impl->failedHeight = 0;
                m_impl->warnedNoSize = false;
                m_impl->warnedCreateFailure = false;
                m_impl->warnedBackendMismatch = false;
                return true;
            }

            m_impl->created = false;
            m_impl->failedWidth = m_impl->pendingWidth;
            m_impl->failedHeight = m_impl->pendingHeight;
            if (!m_impl->warnedCreateFailure)
            {
                Utils::Logger::LogWarning(
                    "RenderTarget",
                    "Render target '" + m_impl->info.debugName +
                        "' could not be created; rendering falls back to the window");
                m_impl->warnedCreateFailure = true;
            }
            return false;
        }
        catch (const std::exception& exception)
        {
            m_impl->created = false;
            m_impl->failedWidth = m_impl->pendingWidth;
            m_impl->failedHeight = m_impl->pendingHeight;
            if (!m_impl->warnedCreateFailure)
            {
                Utils::Logger::LogError(
                    "RenderTarget",
                    "Failed to create render target '" + m_impl->info.debugName +
                        "': " + exception.what(),
                    Utils::LoggerErrorType::NonCritical);
                m_impl->warnedCreateFailure = true;
            }
            return false;
        }
#endif
    }

    RenderTargetVulkanHandles RenderTarget::GetVulkanHandles() const
    {
        RenderTargetVulkanHandles handles;
#ifdef SINGULARITY_ENABLE_VULKAN
        if (m_impl && m_impl->created && m_impl->backend == RenderTargetBackend::Vulkan &&
            m_impl->vulkan)
        {
            handles.colorImage = m_impl->vulkan->GetColorImageHandle();
            handles.colorImageView = m_impl->vulkan->GetColorImageViewHandle();
            handles.depthImage = m_impl->vulkan->GetDepthImageHandle();
            handles.depthImageView = m_impl->vulkan->GetDepthImageViewHandle();
            handles.colorFormat = static_cast<uint64_t>(m_impl->vulkan->GetColorFormat());
            handles.width = m_impl->vulkan->GetWidth();
            handles.height = m_impl->vulkan->GetHeight();
        }
#endif
        return handles;
    }

    uint64_t RenderTarget::GetVulkanColorLayout() const noexcept
    {
#ifdef SINGULARITY_ENABLE_VULKAN
        if (m_impl && m_impl->vulkan)
            return static_cast<uint64_t>(m_impl->vulkan->GetColorLayout());
#endif
        return 0;
    }

    void RenderTarget::SetVulkanColorLayout(uint64_t layout) noexcept
    {
#ifdef SINGULARITY_ENABLE_VULKAN
        if (m_impl && m_impl->vulkan)
            m_impl->vulkan->SetColorLayout(static_cast<vk::ImageLayout>(layout));
#else
        (void)layout;
#endif
    }

    void RenderTarget::Bind()
    {
#ifdef SINGULARITY_ENABLE_OPENGL
        if (m_impl && EnsureOpenGLCreated())
            m_impl->openGl->Bind();
#endif
    }

    void RenderTarget::Unbind()
    {
#ifdef SINGULARITY_ENABLE_OPENGL
        if (m_impl && m_impl->created && m_impl->backend == RenderTargetBackend::OpenGl &&
            m_impl->openGl)
        {
            m_impl->openGl->Unbind();
        }
#endif
    }

    uint32_t RenderTarget::GetWidth() const noexcept
    {
        return m_impl ? m_impl->pendingWidth : 0;
    }

    uint32_t RenderTarget::GetHeight() const noexcept
    {
        return m_impl ? m_impl->pendingHeight : 0;
    }

    TextureFormat RenderTarget::GetColorFormat() const noexcept
    {
        return m_impl ? m_impl->info.colorFormat : TextureFormat::eR8G8B8A8Srgb;
    }

    bool RenderTarget::HasDepth() const noexcept
    {
        return m_impl ? m_impl->info.depth : false;
    }

    const std::string& RenderTarget::GetName() const
    {
        static const std::string emptyName;
        return m_impl ? m_impl->info.debugName : emptyName;
    }

    bool RenderTarget::IsValid() const noexcept
    {
        return m_impl && m_impl->created;
    }

    void* RenderTarget::GetTextureId() const
    {
        if (!m_impl || !m_impl->created)
            return nullptr;

#ifdef SINGULARITY_ENABLE_OPENGL
        if (m_impl->backend == RenderTargetBackend::OpenGl && m_impl->openGl)
            return m_impl->openGl->GetTextureId();
#endif
#ifdef SINGULARITY_ENABLE_VULKAN
        if (m_impl->backend == RenderTargetBackend::Vulkan && m_impl->vulkan)
            return m_impl->vulkan->GetTextureId();
#endif
        return nullptr;
    }

    uint64_t RenderTarget::GetTextureHandle() const
    {
        if (!m_impl)
            return 0;

#ifdef SINGULARITY_ENABLE_OPENGL
        if (m_impl->created && m_impl->backend == RenderTargetBackend::OpenGl && m_impl->openGl)
            return m_impl->openGl->GetTextureHandle();
#endif
#ifdef SINGULARITY_ENABLE_VULKAN
        if (m_impl->created && m_impl->backend == RenderTargetBackend::Vulkan && m_impl->vulkan)
            return m_impl->vulkan->GetTextureHandle();
#endif
        return 0;
    }
}