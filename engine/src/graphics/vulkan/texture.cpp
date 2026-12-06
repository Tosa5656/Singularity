#include "singularity/graphics/vulkan/texture.h"
#include "singularity/utils/resources.h"
#include "singularity/utils/logger.h"

#include <volk.h>
#include <vk_mem_alloc.h>

#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Singularity
{
    namespace Vulkan
    {
        namespace
        {
            [[noreturn]] void ThrowVmaError(const char* operation, VkResult result)
            {
                throw std::runtime_error(
                    std::string(operation) + " failed with Vulkan result " + std::to_string(result));
            }

            [[nodiscard]] uint32_t MipDimension(uint32_t value, uint32_t mipLevel) noexcept
            {
                const uint32_t shifted = mipLevel >= 32 ? 0u : value >> mipLevel;
                return std::max(1u, shifted);
            }

            [[nodiscard]] vk::Format ToVkFormat(TextureFormat format)
            {
                switch (format)
                {
                    case TextureFormat::eR8Unorm:
                        return vk::Format::eR8Unorm;
                    case TextureFormat::eR8G8B8A8Unorm:
                        return vk::Format::eR8G8B8A8Unorm;
                    case TextureFormat::eR8G8B8A8Srgb:
                        return vk::Format::eR8G8B8A8Srgb;
                    case TextureFormat::eR16G16B16A16Sfloat:
                        return vk::Format::eR16G16B16A16Sfloat;
                }

                throw std::runtime_error("Unsupported Vulkan texture format");
            }

            [[nodiscard]] VkImageType ToVkImageType(TextureType type)
            {
                return type == TextureType::e3D ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D;
            }

            [[nodiscard]] vk::ImageViewType ToVkImageViewType(TextureType type)
            {
                switch (type)
                {
                    case TextureType::e2D:
                        return vk::ImageViewType::e2D;
                    case TextureType::eCube:
                        return vk::ImageViewType::eCube;
                    case TextureType::e3D:
                        return vk::ImageViewType::e3D;
                    case TextureType::e2DArray:
                        return vk::ImageViewType::e2DArray;
                }

                return vk::ImageViewType::e2D;
            }

            [[nodiscard]] vk::Filter ToVkFilter(TextureFilter filter)
            {
                return filter == TextureFilter::eNearest ? vk::Filter::eNearest : vk::Filter::eLinear;
            }

            [[nodiscard]] vk::SamplerMipmapMode ToVkMipmapMode(TextureMipmapMode mode)
            {
                return mode == TextureMipmapMode::eNearest
                    ? vk::SamplerMipmapMode::eNearest
                    : vk::SamplerMipmapMode::eLinear;
            }

            [[nodiscard]] vk::SamplerAddressMode ToVkAddressMode(TextureWrap wrap)
            {
                switch (wrap)
                {
                    case TextureWrap::eRepeat:
                        return vk::SamplerAddressMode::eRepeat;
                    case TextureWrap::eMirroredRepeat:
                        return vk::SamplerAddressMode::eMirroredRepeat;
                    case TextureWrap::eClampToEdge:
                        return vk::SamplerAddressMode::eClampToEdge;
                    case TextureWrap::eClampToBorder:
                        return vk::SamplerAddressMode::eClampToBorder;
                }

                return vk::SamplerAddressMode::eRepeat;
            }

            [[nodiscard]] vk::CompareOp ToVkCompareOp(TextureCompareOp compareOp)
            {
                switch (compareOp)
                {
                    case TextureCompareOp::eNone:
                        return vk::CompareOp::eNever;
                    case TextureCompareOp::eLess:
                        return vk::CompareOp::eLess;
                    case TextureCompareOp::eLessOrEqual:
                        return vk::CompareOp::eLessOrEqual;
                    case TextureCompareOp::eGreater:
                        return vk::CompareOp::eGreater;
                    case TextureCompareOp::eGreaterOrEqual:
                        return vk::CompareOp::eGreaterOrEqual;
                    case TextureCompareOp::eEqual:
                        return vk::CompareOp::eEqual;
                    case TextureCompareOp::eNotEqual:
                        return vk::CompareOp::eNotEqual;
                    case TextureCompareOp::eAlways:
                        return vk::CompareOp::eAlways;
                    case TextureCompareOp::eNever:
                        return vk::CompareOp::eNever;
                }

                return vk::CompareOp::eNever;
            }

            struct FinalLayout
            {
                vk::ImageLayout layout = vk::ImageLayout::eShaderReadOnlyOptimal;
                vk::AccessFlags2 accessMask = vk::AccessFlagBits2::eShaderRead;
                vk::PipelineStageFlags2 stageMask = vk::PipelineStageFlagBits2::eFragmentShader;
            };

            [[nodiscard]] FinalLayout GetFinalLayout(TextureUsage usage)
            {
                if (HasTextureUsage(usage, TextureUsage::eSampled))
                {
                    return {
                        vk::ImageLayout::eShaderReadOnlyOptimal,
                        vk::AccessFlagBits2::eShaderRead,
                        vk::PipelineStageFlagBits2::eFragmentShader
                    };
                }

                if (HasTextureUsage(usage, TextureUsage::eRenderTarget))
                {
                    return {
                        vk::ImageLayout::eColorAttachmentOptimal,
                        vk::AccessFlagBits2::eColorAttachmentWrite,
                        vk::PipelineStageFlagBits2::eColorAttachmentOutput
                    };
                }

                if (HasTextureUsage(usage, TextureUsage::eStorage))
                {
                    return {
                        vk::ImageLayout::eGeneral,
                        vk::AccessFlagBits2::eShaderRead | vk::AccessFlagBits2::eShaderWrite,
                        vk::PipelineStageFlagBits2::eComputeShader |
                            vk::PipelineStageFlagBits2::eFragmentShader
                    };
                }

                return {
                    vk::ImageLayout::eGeneral,
                    vk::AccessFlagBits2::eMemoryRead | vk::AccessFlagBits2::eMemoryWrite,
                    vk::PipelineStageFlagBits2::eAllCommands
                };
            }

            void TransitionImageLayout(
                const vk::raii::CommandBuffer& commandBuffer,
                vk::Image image,
                vk::ImageLayout oldLayout,
                vk::ImageLayout newLayout,
                vk::AccessFlags2 srcAccessMask,
                vk::AccessFlags2 dstAccessMask,
                vk::PipelineStageFlags2 srcStageMask,
                vk::PipelineStageFlags2 dstStageMask,
                const vk::ImageSubresourceRange& subresourceRange)
            {
                vk::ImageMemoryBarrier2 barrier;
                barrier.srcStageMask = srcStageMask;
                barrier.srcAccessMask = srcAccessMask;
                barrier.dstStageMask = dstStageMask;
                barrier.dstAccessMask = dstAccessMask;
                barrier.oldLayout = oldLayout;
                barrier.newLayout = newLayout;
                barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                barrier.image = image;
                barrier.subresourceRange = subresourceRange;

                vk::DependencyInfo dependencyInfo;
                dependencyInfo.imageMemoryBarrierCount = 1;
                dependencyInfo.pImageMemoryBarriers = &barrier;
                commandBuffer.pipelineBarrier2(dependencyInfo);
            }

            struct StagingBuffer
            {
                VmaAllocator allocator = nullptr;
                VkBuffer buffer = VK_NULL_HANDLE;
                VmaAllocation allocation = nullptr;

                ~StagingBuffer()
                {
                    if (buffer != VK_NULL_HANDLE && allocator)
                        vmaDestroyBuffer(allocator, buffer, allocation);
                }
            };
        }

        Sampler::Sampler(Device* device, const Singularity::SamplerCreateInfo& createInfo)
        {
            if (!device || !device->GetDevice())
                throw std::runtime_error("Cannot create a Vulkan sampler without a logical device");

            vk::SamplerCreateInfo samplerInfo;
            samplerInfo.magFilter = ToVkFilter(createInfo.magFilter);
            samplerInfo.minFilter = ToVkFilter(createInfo.minFilter);
            samplerInfo.mipmapMode = ToVkMipmapMode(createInfo.mipmapMode);
            samplerInfo.addressModeU = ToVkAddressMode(createInfo.wrapU);
            samplerInfo.addressModeV = ToVkAddressMode(createInfo.wrapV);
            samplerInfo.addressModeW = ToVkAddressMode(createInfo.wrapW);
            samplerInfo.mipLodBias = 0.0f;
            samplerInfo.anisotropyEnable = createInfo.maxAnisotropy > 1.0f;
            samplerInfo.maxAnisotropy = std::max(1.0f, createInfo.maxAnisotropy);
            samplerInfo.compareEnable = createInfo.compareOp != TextureCompareOp::eNone;
            samplerInfo.compareOp = ToVkCompareOp(createInfo.compareOp);
            samplerInfo.minLod = createInfo.minLod;
            samplerInfo.maxLod = createInfo.maxLod;
            samplerInfo.borderColor = vk::BorderColor::eFloatOpaqueBlack;
            samplerInfo.unnormalizedCoordinates = VK_FALSE;

            m_sampler = vk::raii::Sampler(*device->GetDevice(), samplerInfo);

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan sampler");
#endif
        }

        Texture::Texture(const CreateInfo& createInfo)
        {
            m_allocator = createInfo.allocator ? createInfo.allocator->GetAllocator() : nullptr;
            m_device = createInfo.device;
            Create(createInfo.texture);
        }

        Texture::Texture(
            Allocator* allocator,
            Device* device,
            const std::string& filePath,
            TextureFormat format,
            bool generateMipmaps)
            : Texture(allocator, device, Utils::ResourceManager::LoadTexture(filePath),
                      format, generateMipmaps) {}

        Texture::Texture(
            Allocator* allocator,
            Device* device,
            const Singularity::TextureData& data,
            TextureFormat format,
            bool generateMipmaps)
            : Texture(CreateInfo{
                  allocator,
                  device,
                  Singularity::TextureCreateInfo::FromData(data, format, generateMipmaps)
              }) {}

        Texture::~Texture()
        {
            Release();
        }

        Texture::Texture(Texture&& other) noexcept
            : m_allocator(other.m_allocator),
              m_device(other.m_device),
              m_allocation(other.m_allocation),
              m_image(other.m_image),
              m_imageView(std::move(other.m_imageView)),
              m_format(other.m_format),
              m_extent(other.m_extent),
              m_mipLevels(other.m_mipLevels),
              m_arrayLayers(other.m_arrayLayers),
              m_layout(other.m_layout)
        {
            other.m_allocator = nullptr;
            other.m_device = nullptr;
            other.m_allocation = nullptr;
            other.m_image = VK_NULL_HANDLE;
            other.m_format = vk::Format::eUndefined;
            other.m_extent = vk::Extent3D(0, 0, 1);
            other.m_mipLevels = 1;
            other.m_arrayLayers = 1;
            other.m_layout = vk::ImageLayout::eUndefined;
        }

        Texture& Texture::operator=(Texture&& other) noexcept
        {
            if (this != &other)
            {
                Release();

                m_allocator = other.m_allocator;
                m_device = other.m_device;
                m_allocation = other.m_allocation;
                m_image = other.m_image;
                m_imageView = std::move(other.m_imageView);
                m_format = other.m_format;
                m_extent = other.m_extent;
                m_mipLevels = other.m_mipLevels;
                m_arrayLayers = other.m_arrayLayers;
                m_layout = other.m_layout;

                other.m_allocator = nullptr;
                other.m_device = nullptr;
                other.m_allocation = nullptr;
                other.m_image = VK_NULL_HANDLE;
                other.m_format = vk::Format::eUndefined;
                other.m_extent = vk::Extent3D(0, 0, 1);
                other.m_mipLevels = 1;
                other.m_arrayLayers = 1;
                other.m_layout = vk::ImageLayout::eUndefined;
            }

            return *this;
        }

        void Texture::Create(const Singularity::TextureCreateInfo& createInfo)
        {
            if (!m_allocator)
                throw std::runtime_error("Cannot create a Vulkan texture without a memory allocator");
            if (!m_device || !m_device->GetDevice())
                throw std::runtime_error("Cannot create a Vulkan texture without a logical device");

            ValidateTextureCreateInfo(createInfo);
            if (createInfo.generateMipmaps && createInfo.subresources.empty())
                throw std::runtime_error("Cannot generate mipmaps for a texture without pixel data");

            m_format = ToVkFormat(createInfo.format);
            m_mipLevels = createInfo.generateMipmaps && createInfo.mipLevels <= 1
                ? CalculateMipLevelCount(createInfo.width, createInfo.height, createInfo.depth)
                : createInfo.mipLevels;
            m_arrayLayers = createInfo.arrayLayers;
            m_extent = vk::Extent3D(
                createInfo.width,
                createInfo.height,
                createInfo.type == TextureType::e3D ? createInfo.depth : 1);

            VkImageUsageFlags usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
            if (HasTextureUsage(createInfo.usage, TextureUsage::eSampled))
                usage |= VK_IMAGE_USAGE_SAMPLED_BIT;
            if (HasTextureUsage(createInfo.usage, TextureUsage::eRenderTarget))
                usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
            if (HasTextureUsage(createInfo.usage, TextureUsage::eStorage))
                usage |= VK_IMAGE_USAGE_STORAGE_BIT;
            if (HasTextureUsage(createInfo.usage, TextureUsage::eTransferSource) ||
                createInfo.generateMipmaps)
                usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
            if (HasTextureUsage(createInfo.usage, TextureUsage::eTransferDestination))
                usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;

            VkImageCreateInfo imageInfo{};
            imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
            imageInfo.imageType = ToVkImageType(createInfo.type);
            imageInfo.format = static_cast<VkFormat>(m_format);
            imageInfo.extent = VkExtent3D{
                createInfo.width,
                createInfo.height,
                createInfo.type == TextureType::e3D ? createInfo.depth : 1
            };
            imageInfo.mipLevels = m_mipLevels;
            imageInfo.arrayLayers = createInfo.type == TextureType::e3D ? 1 : m_arrayLayers;
            imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
            imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
            imageInfo.usage = usage;
            imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
            imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            if (createInfo.type == TextureType::eCube)
                imageInfo.flags |= VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;

            VmaAllocationCreateInfo allocationInfo{};
            allocationInfo.usage = VMA_MEMORY_USAGE_AUTO;
            allocationInfo.requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;

            const VkResult result = vmaCreateImage(
                m_allocator, &imageInfo, &allocationInfo, &m_image, &m_allocation, nullptr);
            if (result != VK_SUCCESS)
            {
                m_image = VK_NULL_HANDLE;
                m_allocation = nullptr;
                ThrowVmaError("Creating Vulkan image", result);
            }

            try
            {
                vk::ImageViewCreateInfo viewInfo;
                viewInfo.image = static_cast<vk::Image>(m_image);
                viewInfo.viewType = ToVkImageViewType(createInfo.type);
                viewInfo.format = m_format;
                viewInfo.components.r = vk::ComponentSwizzle::eIdentity;
                viewInfo.components.g = vk::ComponentSwizzle::eIdentity;
                viewInfo.components.b = vk::ComponentSwizzle::eIdentity;
                viewInfo.components.a = vk::ComponentSwizzle::eIdentity;
                viewInfo.subresourceRange = vk::ImageSubresourceRange(
                    vk::ImageAspectFlagBits::eColor,
                    0,
                    m_mipLevels,
                    0,
                    m_arrayLayers);

                m_imageView = vk::raii::ImageView(*m_device->GetDevice(), viewInfo);
                Upload(createInfo);
            }
            catch (...)
            {
                Release();
                throw;
            }

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan " + std::to_string(m_extent.width) + "x" +
                std::to_string(m_extent.height) + " texture with " + std::to_string(m_mipLevels) +
                " mip level(s) and " + std::to_string(m_arrayLayers) + " array layer(s)");
#endif
        }

        void Texture::Upload(const Singularity::TextureCreateInfo& createInfo)
        {
            constexpr vk::DeviceSize alignment = 16;
            const uint32_t bytesPerPixel = GetTextureFormatBytesPerPixel(createInfo.format);
            const vk::ImageAspectFlags aspectMask = vk::ImageAspectFlagBits::eColor;
            const vk::ImageSubresourceRange fullRange(
                aspectMask, 0, m_mipLevels, 0, m_arrayLayers);

            const FinalLayout finalLayout = GetFinalLayout(createInfo.usage);

            std::vector<vk::DeviceSize> stagingOffsets;
            stagingOffsets.reserve(createInfo.subresources.size());
            vk::DeviceSize stagingSize = 0;

            for (const TextureSubresource& subresource : createInfo.subresources)
            {
                const uint32_t mipWidth = MipDimension(m_extent.width, subresource.mipLevel);
                const uint32_t mipHeight = MipDimension(m_extent.height, subresource.mipLevel);
                const uint32_t mipDepth = MipDimension(m_extent.depth, subresource.mipLevel);

                const uint32_t width = subresource.width != 0 ? subresource.width : mipWidth;
                const uint32_t height = subresource.height != 0 ? subresource.height : mipHeight;
                const uint32_t depth = subresource.depth != 0
                    ? subresource.depth
                    : (createInfo.type == TextureType::e3D ? mipDepth : 1);

                const uint32_t tightRowPitch = width * bytesPerPixel;
                const uint32_t sourceRowPitch = subresource.rowPitch != 0
                    ? subresource.rowPitch
                    : tightRowPitch;
                if (sourceRowPitch < tightRowPitch)
                    throw std::runtime_error("Texture subresource row pitch is smaller than its width");

                const vk::DeviceSize sourceSize =
                    static_cast<vk::DeviceSize>(sourceRowPitch) * height * depth;
                if (subresource.size != 0 && subresource.size < sourceSize)
                    throw std::runtime_error("Texture subresource size is smaller than its dimensions require");

                stagingSize = (stagingSize + alignment - 1) & ~(alignment - 1);
                stagingOffsets.push_back(stagingSize);
                stagingSize += static_cast<vk::DeviceSize>(tightRowPitch) * height * depth;
            }

            const bool needsMipmapGeneration = createInfo.generateMipmaps && m_mipLevels > 1;

            StagingBuffer staging;
            staging.allocator = m_allocator;

            if (!createInfo.subresources.empty())
            {
                if (stagingSize == 0)
                    throw std::runtime_error("Cannot upload an empty Vulkan texture");

                VkBufferCreateInfo stagingInfo{};
                stagingInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
                stagingInfo.size = stagingSize;
                stagingInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
                stagingInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

                VmaAllocationCreateInfo stagingAllocationInfo{};
                stagingAllocationInfo.usage = VMA_MEMORY_USAGE_AUTO;
                stagingAllocationInfo.flags =
                    VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                    VMA_ALLOCATION_CREATE_MAPPED_BIT;
                stagingAllocationInfo.requiredFlags =
                    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;

                VmaAllocationInfo allocationResult{};
                const VkResult result = vmaCreateBuffer(
                    m_allocator,
                    &stagingInfo,
                    &stagingAllocationInfo,
                    &staging.buffer,
                    &staging.allocation,
                    &allocationResult);
                if (result != VK_SUCCESS)
                {
                    staging.buffer = VK_NULL_HANDLE;
                    staging.allocation = nullptr;
                    ThrowVmaError("Creating a Vulkan staging buffer", result);
                }

                if (!allocationResult.pMappedData)
                    throw std::runtime_error("Failed to map the Vulkan texture staging buffer");

                for (size_t index = 0; index < createInfo.subresources.size(); ++index)
                {
                    const TextureSubresource& subresource = createInfo.subresources[index];
                    const uint32_t mipWidth = MipDimension(m_extent.width, subresource.mipLevel);
                    const uint32_t mipHeight = MipDimension(m_extent.height, subresource.mipLevel);
                    const uint32_t mipDepth = MipDimension(m_extent.depth, subresource.mipLevel);

                    const uint32_t width = subresource.width != 0 ? subresource.width : mipWidth;
                    const uint32_t height = subresource.height != 0 ? subresource.height : mipHeight;
                    const uint32_t depth = subresource.depth != 0
                        ? subresource.depth
                        : (createInfo.type == TextureType::e3D ? mipDepth : 1);

                    const uint32_t tightRowPitch = width * bytesPerPixel;
                    const uint32_t sourceRowPitch = subresource.rowPitch != 0
                        ? subresource.rowPitch
                        : tightRowPitch;

                    const auto* source = static_cast<const std::byte*>(subresource.pixels);
                    auto* destination = static_cast<std::byte*>(allocationResult.pMappedData) +
                        stagingOffsets[index];

                    for (uint32_t slice = 0; slice < depth; ++slice)
                    {
                        for (uint32_t row = 0; row < height; ++row)
                        {
                            const size_t destinationOffset =
                                (static_cast<size_t>(slice) * height + row) * tightRowPitch;
                            const size_t sourceOffset =
                                (static_cast<size_t>(slice) * height + row) * sourceRowPitch;

                            std::memcpy(
                                destination + destinationOffset,
                                source + sourceOffset,
                                tightRowPitch);
                        }
                    }
                }

                const VkResult flushResult = vmaFlushAllocation(
                    m_allocator, staging.allocation, 0, stagingSize);
                if (flushResult != VK_SUCCESS)
                    ThrowVmaError("Flushing the Vulkan texture staging buffer", flushResult);
            }
            else if (needsMipmapGeneration)
            {
                throw std::runtime_error("Cannot generate mipmaps for a texture without pixel data");
            }

            vk::CommandPoolCreateInfo poolInfo;
            poolInfo.flags = vk::CommandPoolCreateFlagBits::eTransient;
            poolInfo.queueFamilyIndex = m_device->GetGraphicsQueueFamilyIndex();
            vk::raii::CommandPool commandPool(*m_device->GetDevice(), poolInfo);

            vk::CommandBufferAllocateInfo allocateInfo;
            allocateInfo.commandPool = static_cast<vk::CommandPool>(commandPool);
            allocateInfo.level = vk::CommandBufferLevel::ePrimary;
            allocateInfo.commandBufferCount = 1;
            vk::raii::CommandBuffers commandBuffers(*m_device->GetDevice(), allocateInfo);

            vk::raii::CommandBuffer& commandBuffer = commandBuffers.front();

            vk::CommandBufferBeginInfo beginInfo;
            beginInfo.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit;
            commandBuffer.begin(beginInfo);

            TransitionImageLayout(
                commandBuffer,
                m_image,
                vk::ImageLayout::eUndefined,
                vk::ImageLayout::eTransferDstOptimal,
                {},
                vk::AccessFlagBits2::eTransferWrite,
                {},
                vk::PipelineStageFlagBits2::eTransfer,
                fullRange);

            for (size_t index = 0; index < createInfo.subresources.size(); ++index)
            {
                const TextureSubresource& subresource = createInfo.subresources[index];
                const uint32_t mipWidth = MipDimension(m_extent.width, subresource.mipLevel);
                const uint32_t mipHeight = MipDimension(m_extent.height, subresource.mipLevel);
                const uint32_t mipDepth = MipDimension(m_extent.depth, subresource.mipLevel);

                const uint32_t width = subresource.width != 0 ? subresource.width : mipWidth;
                const uint32_t height = subresource.height != 0 ? subresource.height : mipHeight;
                const uint32_t depth = subresource.depth != 0
                    ? subresource.depth
                    : (createInfo.type == TextureType::e3D ? mipDepth : 1);

                vk::BufferImageCopy region;
                region.bufferOffset = stagingOffsets[index];
                region.bufferRowLength = 0;
                region.bufferImageHeight = 0;
                region.imageSubresource = vk::ImageSubresourceLayers(
                    aspectMask, subresource.mipLevel, subresource.arrayLayer, 1);
                region.imageOffset = vk::Offset3D(0, 0, 0);
                region.imageExtent = vk::Extent3D(width, height, depth);

                commandBuffer.copyBufferToImage(
                    staging.buffer,
                    m_image,
                    vk::ImageLayout::eTransferDstOptimal,
                    region);
            }

            if (needsMipmapGeneration)
            {
                const bool hasBaseLevel = std::ranges::any_of(
                    createInfo.subresources,
                    [](const TextureSubresource& subresource) {
                        return subresource.mipLevel == 0;
                    });
                if (!hasBaseLevel)
                    throw std::runtime_error("Cannot generate mipmaps without a base mip level");

                TransitionImageLayout(
                    commandBuffer,
                    m_image,
                    vk::ImageLayout::eTransferDstOptimal,
                    vk::ImageLayout::eTransferSrcOptimal,
                    vk::AccessFlagBits2::eTransferWrite,
                    vk::AccessFlagBits2::eTransferRead,
                    vk::PipelineStageFlagBits2::eTransfer,
                    vk::PipelineStageFlagBits2::eTransfer,
                    vk::ImageSubresourceRange(aspectMask, 0, 1, 0, m_arrayLayers));

                for (uint32_t mipLevel = 1; mipLevel < m_mipLevels; ++mipLevel)
                {
                    const uint32_t sourceWidth = MipDimension(m_extent.width, mipLevel - 1);
                    const uint32_t sourceHeight = MipDimension(m_extent.height, mipLevel - 1);
                    const uint32_t sourceDepth = MipDimension(m_extent.depth, mipLevel - 1);
                    const uint32_t targetWidth = MipDimension(m_extent.width, mipLevel);
                    const uint32_t targetHeight = MipDimension(m_extent.height, mipLevel);
                    const uint32_t targetDepth = MipDimension(m_extent.depth, mipLevel);

                    for (uint32_t layer = 0; layer < m_arrayLayers; ++layer)
                    {
                        vk::ImageBlit blit;
                        blit.srcSubresource = vk::ImageSubresourceLayers(
                            aspectMask, mipLevel - 1, layer, 1);
                        blit.srcOffsets[0] = vk::Offset3D(0, 0, 0);
                        blit.srcOffsets[1] = vk::Offset3D(
                            static_cast<int32_t>(sourceWidth),
                            static_cast<int32_t>(sourceHeight),
                            static_cast<int32_t>(sourceDepth));

                        blit.dstSubresource = vk::ImageSubresourceLayers(
                            aspectMask, mipLevel, layer, 1);
                        blit.dstOffsets[0] = vk::Offset3D(0, 0, 0);
                        blit.dstOffsets[1] = vk::Offset3D(
                            static_cast<int32_t>(targetWidth),
                            static_cast<int32_t>(targetHeight),
                            static_cast<int32_t>(targetDepth));

                        commandBuffer.blitImage(
                            m_image,
                            vk::ImageLayout::eTransferSrcOptimal,
                            m_image,
                            vk::ImageLayout::eTransferDstOptimal,
                            blit,
                            vk::Filter::eLinear);
                    }

                    TransitionImageLayout(
                        commandBuffer,
                        m_image,
                        vk::ImageLayout::eTransferDstOptimal,
                        vk::ImageLayout::eTransferSrcOptimal,
                        vk::AccessFlagBits2::eTransferWrite,
                        vk::AccessFlagBits2::eTransferRead,
                        vk::PipelineStageFlagBits2::eTransfer,
                        vk::PipelineStageFlagBits2::eTransfer,
                        vk::ImageSubresourceRange(aspectMask, mipLevel, 1, 0, m_arrayLayers));
                }

                TransitionImageLayout(
                    commandBuffer,
                    m_image,
                    vk::ImageLayout::eTransferSrcOptimal,
                    finalLayout.layout,
                    vk::AccessFlagBits2::eTransferRead,
                    finalLayout.accessMask,
                    vk::PipelineStageFlagBits2::eTransfer,
                    finalLayout.stageMask,
                    fullRange);
            }
            else
            {
                TransitionImageLayout(
                    commandBuffer,
                    m_image,
                    vk::ImageLayout::eTransferDstOptimal,
                    finalLayout.layout,
                    vk::AccessFlagBits2::eTransferWrite,
                    finalLayout.accessMask,
                    vk::PipelineStageFlagBits2::eTransfer,
                    finalLayout.stageMask,
                    fullRange);
            }

            commandBuffer.end();

            vk::raii::Fence fence = m_device->GetDevice()->createFence({});

            vk::SubmitInfo submitInfo;
            submitInfo.commandBufferCount = 1;
            submitInfo.pCommandBuffers = &*commandBuffer;
            m_device->GetGraphicsQueue()->submit(submitInfo, *fence);

            const vk::Result waitResult = m_device->GetDevice()->waitForFences(
                *fence, vk::True, std::numeric_limits<uint64_t>::max());
            if (waitResult != vk::Result::eSuccess)
                throw std::runtime_error("Failed to wait for the Vulkan texture upload");

            m_layout = finalLayout.layout;
        }

        void Texture::Release() noexcept
        {
            m_imageView.clear();

            if (m_image != VK_NULL_HANDLE && m_allocator)
                vmaDestroyImage(m_allocator, m_image, m_allocation);

            m_allocator = nullptr;
            m_device = nullptr;
            m_allocation = nullptr;
            m_image = VK_NULL_HANDLE;
            m_format = vk::Format::eUndefined;
            m_extent = vk::Extent3D(0, 0, 1);
            m_mipLevels = 1;
            m_arrayLayers = 1;
            m_layout = vk::ImageLayout::eUndefined;
        }
    }
}
