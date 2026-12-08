#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include <singularitylib_export.h>

#include "texture.h"

namespace Singularity
{
    struct SINGULARITY_EXPORT RenderTargetCreateInfo
    {
        uint32_t width = 0;
        uint32_t height = 0;
        TextureFormat colorFormat = TextureFormat::eR8G8B8A8Srgb;
        bool depth = true;
        std::string debugName;
    };

    struct SINGULARITY_EXPORT RenderTargetVulkanContext
    {
        void* device = nullptr;
        void* allocator = nullptr;
        void* physicalDevice = nullptr;
        uint64_t depthFormat = 0;
    };

    struct SINGULARITY_EXPORT RenderTargetVulkanHandles
    {
        void* colorImage = nullptr;
        void* colorImageView = nullptr;
        void* depthImage = nullptr;
        void* depthImageView = nullptr;
        uint64_t colorFormat = 0;
        uint32_t width = 0;
        uint32_t height = 0;
    };

    class SINGULARITY_EXPORT RenderTarget
    {
    public:
        explicit RenderTarget(const RenderTargetCreateInfo& createInfo);
        ~RenderTarget();

        RenderTarget(const RenderTarget&) = delete;
        RenderTarget& operator=(const RenderTarget&) = delete;
        RenderTarget(RenderTarget&&) noexcept;
        RenderTarget& operator=(RenderTarget&&) noexcept;

        void Resize(uint32_t width, uint32_t height);
        void Destroy();

        void Bind();
        void Unbind();

        [[nodiscard]] uint32_t GetWidth() const noexcept;
        [[nodiscard]] uint32_t GetHeight() const noexcept;
        [[nodiscard]] TextureFormat GetColorFormat() const noexcept;
        [[nodiscard]] bool HasDepth() const noexcept;
        [[nodiscard]] const std::string& GetName() const;
        [[nodiscard]] bool IsValid() const noexcept;

        [[nodiscard]] void* GetTextureId() const;
        [[nodiscard]] uint64_t GetTextureHandle() const;

        [[nodiscard]] bool EnsureOpenGLCreated();
        [[nodiscard]] bool EnsureVulkanCreated(const RenderTargetVulkanContext& context);
        [[nodiscard]] RenderTargetVulkanHandles GetVulkanHandles() const;
        [[nodiscard]] uint64_t GetVulkanColorLayout() const noexcept;
        void SetVulkanColorLayout(uint64_t layout) noexcept;

    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };
}
