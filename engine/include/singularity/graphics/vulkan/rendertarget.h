#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>

#include "../texture.h"
#include "buffer.h"
#include "depth_buffer.h"
#include "devices.h"
#include "texture.h"

#include <cstdint>
#include <string>

namespace Singularity
{
    namespace Vulkan
    {
        class SINGULARITY_EXPORT RenderTarget
        {
        public:
            struct Context
            {
                Device* device = nullptr;
                Allocator* allocator = nullptr;
                const vk::raii::PhysicalDevice* physicalDevice = nullptr;
                vk::Format depthFormat = vk::Format::eUndefined;
            };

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
                        const Context& context,
                        const std::string& debugName);
            void Destroy();

            [[nodiscard]] uint32_t GetWidth() const noexcept { return m_width; }
            [[nodiscard]] uint32_t GetHeight() const noexcept { return m_height; }
            [[nodiscard]] vk::Format GetColorFormat() const noexcept { return m_colorFormat; }
            [[nodiscard]] bool HasDepth() const noexcept { return m_hasDepth; }
            [[nodiscard]] vk::ImageLayout GetColorLayout() const noexcept { return m_colorLayout; }
            void SetColorLayout(vk::ImageLayout layout) noexcept { m_colorLayout = layout; }

            [[nodiscard]] void* GetColorImageHandle() const noexcept;
            [[nodiscard]] void* GetColorImageViewHandle() const noexcept;
            [[nodiscard]] void* GetDepthImageHandle() const noexcept;
            [[nodiscard]] void* GetDepthImageViewHandle() const noexcept;
            [[nodiscard]] void* GetTextureId() const noexcept;
            [[nodiscard]] uint64_t GetTextureHandle() const noexcept;
            [[nodiscard]] bool IsValid() const noexcept { return m_colorTexture.IsValid(); }

        private:
            Device* m_device = nullptr;
            Texture m_colorTexture;
            DepthBuffer m_depthBuffer;
            VkImage m_rawColorImage = VK_NULL_HANDLE;
            VkImage m_rawDepthImage = VK_NULL_HANDLE;
            VkImageView m_rawColorView = VK_NULL_HANDLE;
            VkImageView m_rawDepthView = VK_NULL_HANDLE;
            vk::Format m_colorFormat = vk::Format::eUndefined;
            vk::ImageLayout m_colorLayout = vk::ImageLayout::eUndefined;
            uint32_t m_width = 0;
            uint32_t m_height = 0;
            bool m_hasDepth = false;
        };
    }
}