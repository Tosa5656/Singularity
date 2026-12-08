#include "singularity/graphics/vulkan/rendertarget.h"

#include "singularity/graphics/vulkan/texture.h"
#include "singularity/utils/logger.h"

#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace Singularity
{
    namespace Vulkan
    {
        namespace
        {
            template<typename Handle>
            [[nodiscard]] void* HandleToPointer(Handle handle) noexcept
            {
                if constexpr (std::is_pointer_v<Handle>)
                    return reinterpret_cast<void*>(handle);
                else
                    return reinterpret_cast<void*>(static_cast<uintptr_t>(handle));
            }
        }

        RenderTarget::~RenderTarget()
        {
            Destroy();
        }

        RenderTarget::RenderTarget(RenderTarget&& other) noexcept
            : m_device(other.m_device)
            , m_colorTexture(std::move(other.m_colorTexture))
            , m_depthBuffer(std::move(other.m_depthBuffer))
            , m_rawColorImage(other.m_rawColorImage)
            , m_rawDepthImage(other.m_rawDepthImage)
            , m_rawColorView(other.m_rawColorView)
            , m_rawDepthView(other.m_rawDepthView)
            , m_colorFormat(other.m_colorFormat)
            , m_colorLayout(other.m_colorLayout)
            , m_width(other.m_width)
            , m_height(other.m_height)
            , m_hasDepth(other.m_hasDepth)
        {
            other.m_device = nullptr;
            other.m_rawColorImage = VK_NULL_HANDLE;
            other.m_rawDepthImage = VK_NULL_HANDLE;
            other.m_rawColorView = VK_NULL_HANDLE;
            other.m_rawDepthView = VK_NULL_HANDLE;
            other.m_colorFormat = vk::Format::eUndefined;
            other.m_colorLayout = vk::ImageLayout::eUndefined;
            other.m_width = 0;
            other.m_height = 0;
            other.m_hasDepth = false;
        }

        RenderTarget& RenderTarget::operator=(RenderTarget&& other) noexcept
        {
            if (this != &other)
            {
                Destroy();

                m_device = other.m_device;
                m_colorTexture = std::move(other.m_colorTexture);
                m_depthBuffer = std::move(other.m_depthBuffer);
                m_rawColorImage = other.m_rawColorImage;
                m_rawDepthImage = other.m_rawDepthImage;
                m_rawColorView = other.m_rawColorView;
                m_rawDepthView = other.m_rawDepthView;
                m_colorFormat = other.m_colorFormat;
                m_colorLayout = other.m_colorLayout;
                m_width = other.m_width;
                m_height = other.m_height;
                m_hasDepth = other.m_hasDepth;

                other.m_device = nullptr;
                other.m_rawColorImage = VK_NULL_HANDLE;
                other.m_rawDepthImage = VK_NULL_HANDLE;
                other.m_rawColorView = VK_NULL_HANDLE;
                other.m_rawDepthView = VK_NULL_HANDLE;
                other.m_colorFormat = vk::Format::eUndefined;
                other.m_colorLayout = vk::ImageLayout::eUndefined;
                other.m_width = 0;
                other.m_height = 0;
                other.m_hasDepth = false;
            }

            return *this;
        }

        bool RenderTarget::Create(uint32_t width,
                                  uint32_t height,
                                  TextureFormat colorFormat,
                                  bool depth,
                                  const Context& context,
                                  const std::string& debugName)
        {
            Destroy();

            if (width == 0 || height == 0)
                return false;
            if (!context.device || !context.allocator)
                throw std::runtime_error(
                    "Cannot create a Vulkan render target without a device and a memory allocator");
            if (!context.physicalDevice)
                throw std::runtime_error(
                    "Cannot create a Vulkan render target without a physical device");

            m_device = context.device;

            const vk::Format vkColorFormat = ToVkFormat(colorFormat);
            const vk::FormatProperties properties =
                context.physicalDevice->getFormatProperties(vkColorFormat);
            constexpr vk::FormatFeatureFlags requiredFeatures =
                vk::FormatFeatureFlagBits::eColorAttachment |
                vk::FormatFeatureFlagBits::eSampledImage |
                vk::FormatFeatureFlagBits::eBlitSrc |
                vk::FormatFeatureFlagBits::eSampledImageFilterLinear;
            if ((properties.optimalTilingFeatures & requiredFeatures) != requiredFeatures)
            {
                Utils::Logger::LogError(
                    "Vulkan",
                    "Color format " + vk::to_string(vkColorFormat) +
                        " cannot be used as a sampled render target",
                    Utils::LoggerErrorType::NonCritical);
                m_device = nullptr;
                return false;
            }

            TextureCreateInfo colorInfo;
            colorInfo.type = TextureType::e2D;
            colorInfo.format = colorFormat;
            colorInfo.width = width;
            colorInfo.height = height;
            colorInfo.usage = TextureUsage::eRenderTarget | TextureUsage::eSampled |
                TextureUsage::eTransferSource;
            colorInfo.debugName = debugName.empty() ? "RenderTarget color" : debugName;

            Texture::CreateInfo textureCreateInfo;
            textureCreateInfo.allocator = context.allocator;
            textureCreateInfo.device = context.device;
            textureCreateInfo.texture = colorInfo;

            try
            {
                m_colorTexture = Texture(textureCreateInfo);
            }
            catch (...)
            {
                m_device = nullptr;
                throw;
            }

            m_rawColorImage = static_cast<VkImage>(m_colorTexture.GetImage());
            m_rawColorView = static_cast<VkImageView>(
                static_cast<vk::ImageView>(**m_colorTexture.GetImageView()));
            m_colorFormat = vkColorFormat;
            m_colorLayout = m_colorTexture.GetLayout();

            if (depth)
            {
                if (context.depthFormat == vk::Format::eUndefined)
                {
                    Utils::Logger::LogError(
                        "Vulkan",
                        "Cannot create a Vulkan render target depth attachment without a depth format",
                        Utils::LoggerErrorType::NonCritical);
                    Destroy();
                    return false;
                }

                try
                {
                    m_depthBuffer.Create(
                        context.allocator,
                        context.device,
                        vk::Extent2D(width, height),
                        context.depthFormat);
                }
                catch (...)
                {
                    Destroy();
                    throw;
                }

                m_rawDepthView = static_cast<VkImageView>(
                    static_cast<vk::ImageView>(**m_depthBuffer.GetImageView()));
                m_rawDepthImage = static_cast<VkImage>(m_depthBuffer.GetImage());
                m_hasDepth = true;
            }

            m_width = width;
            m_height = height;

#ifndef NDEBUG
            Utils::Logger::LogInfo(
                "Vulkan",
                "Created Vulkan render target " + std::to_string(m_width) + "x" +
                    std::to_string(m_height) + " (" + vk::to_string(vkColorFormat) +
                    ", depth texture: " + (m_hasDepth ? "yes" : "no") +
                    (debugName.empty() ? "" : ", " + debugName) + ")");
#endif
            return true;
        }

        void RenderTarget::Destroy()
        {
            const bool hasResources = m_colorTexture.IsValid() || m_depthBuffer.IsValid();
            if (hasResources && m_device && m_device->GetDevice())
                m_device->GetDevice()->waitIdle();

            m_colorTexture = Texture();
            m_depthBuffer = DepthBuffer();
            m_rawColorImage = VK_NULL_HANDLE;
            m_rawDepthImage = VK_NULL_HANDLE;
            m_rawColorView = VK_NULL_HANDLE;
            m_rawDepthView = VK_NULL_HANDLE;
            m_colorFormat = vk::Format::eUndefined;
            m_colorLayout = vk::ImageLayout::eUndefined;
            m_width = 0;
            m_height = 0;
            m_hasDepth = false;
            m_device = nullptr;
        }

        void* RenderTarget::GetColorImageHandle() const noexcept
        {
            return HandleToPointer(m_rawColorImage);
        }

        void* RenderTarget::GetColorImageViewHandle() const noexcept
        {
            return HandleToPointer(m_rawColorView);
        }

        void* RenderTarget::GetDepthImageHandle() const noexcept
        {
            return HandleToPointer(m_rawDepthImage);
        }

        void* RenderTarget::GetDepthImageViewHandle() const noexcept
        {
            return HandleToPointer(m_rawDepthView);
        }

        void* RenderTarget::GetTextureId() const noexcept
        {
            return GetColorImageViewHandle();
        }

        uint64_t RenderTarget::GetTextureHandle() const noexcept
        {
            return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(static_cast<VkImageView>(**m_colorTexture.GetImageView())));
        }
    }
}