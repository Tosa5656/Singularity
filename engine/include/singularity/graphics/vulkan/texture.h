#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>

#include "buffer.h"
#include "devices.h"
#include "../texture.h"

#include <cstdint>
#include <string>

namespace Singularity
{
    namespace Vulkan
    {
        [[nodiscard]] vk::Format ToVkFormat(TextureFormat format);

        class SINGULARITY_EXPORT Sampler
        {
        public:
            Sampler() noexcept = default;
            explicit Sampler(Device* device, const Singularity::SamplerCreateInfo& createInfo);
            ~Sampler() = default;

            Sampler(const Sampler&) = delete;
            Sampler& operator=(const Sampler&) = delete;
            Sampler(Sampler&& other) noexcept = default;
            Sampler& operator=(Sampler&& other) noexcept = default;

            [[nodiscard]] vk::Sampler GetSampler() const noexcept { return *m_sampler; }
            [[nodiscard]] bool IsValid() const noexcept { return m_sampler != nullptr; }
            explicit operator bool() const noexcept { return IsValid(); }

        private:
            vk::raii::Sampler m_sampler = nullptr;
        };

        class SINGULARITY_EXPORT Texture
        {
        public:
            struct CreateInfo
            {
                Allocator* allocator = nullptr;
                Device* device = nullptr;
                Singularity::TextureCreateInfo texture;
            };

            Texture() noexcept = default;
            explicit Texture(const CreateInfo& createInfo);
            Texture(Allocator* allocator,
                    Device* device,
                    const std::string& filePath,
                    TextureFormat format = TextureFormat::eR8G8B8A8Srgb,
                    bool generateMipmaps = true);
            Texture(Allocator* allocator,
                    Device* device,
                    const Singularity::TextureData& data,
                    TextureFormat format = TextureFormat::eR8G8B8A8Srgb,
                    bool generateMipmaps = true);
            ~Texture();

            Texture(const Texture&) = delete;
            Texture& operator=(const Texture&) = delete;
            Texture(Texture&& other) noexcept;
            Texture& operator=(Texture&& other) noexcept;

            [[nodiscard]] vk::Image GetImage() const noexcept { return static_cast<vk::Image>(m_image); }
            [[nodiscard]] vk::raii::ImageView* GetImageView() noexcept { return &m_imageView; }
            [[nodiscard]] const vk::raii::ImageView* GetImageView() const noexcept { return &m_imageView; }
            [[nodiscard]] vk::Format GetFormat() const noexcept { return m_format; }
            [[nodiscard]] vk::Extent3D GetExtent() const noexcept { return m_extent; }
            [[nodiscard]] uint32_t GetMipLevels() const noexcept { return m_mipLevels; }
            [[nodiscard]] uint32_t GetArrayLayers() const noexcept { return m_arrayLayers; }
            [[nodiscard]] vk::ImageLayout GetLayout() const noexcept { return m_layout; }
            [[nodiscard]] bool IsValid() const noexcept { return m_image != VK_NULL_HANDLE; }
            explicit operator bool() const noexcept { return IsValid(); }

        private:
            void Create(const Singularity::TextureCreateInfo& createInfo);
            void Upload(const Singularity::TextureCreateInfo& createInfo);
            void Release() noexcept;

            VmaAllocator m_allocator = nullptr;
            Device* m_device = nullptr;
            VmaAllocation m_allocation = nullptr;
            VkImage m_image = VK_NULL_HANDLE;
            vk::raii::ImageView m_imageView = nullptr;
            vk::Format m_format = vk::Format::eUndefined;
            vk::Extent3D m_extent{};
            uint32_t m_mipLevels = 1;
            uint32_t m_arrayLayers = 1;
            vk::ImageLayout m_layout = vk::ImageLayout::eUndefined;
        };
    }
}