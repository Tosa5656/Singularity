#include "singularity/graphics/vulkan/depth_buffer.h"
#include "singularity/utils/logger.h"

#include <volk.h>
#include <vk_mem_alloc.h>

#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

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
        }

        DepthBuffer::DepthBuffer(
            Allocator* allocator,
            Device* device,
            vk::Extent2D extent,
            vk::Format format)
        {
            Create(allocator, device, extent, format);
        }

        DepthBuffer::~DepthBuffer()
        {
            Release();
        }

        DepthBuffer::DepthBuffer(DepthBuffer&& other) noexcept
            : m_allocator(other.m_allocator),
              m_device(other.m_device),
              m_allocation(other.m_allocation),
              m_image(other.m_image),
              m_imageView(std::move(other.m_imageView)),
              m_format(other.m_format),
              m_extent(other.m_extent)
        {
            other.m_allocator = nullptr;
            other.m_device = nullptr;
            other.m_allocation = nullptr;
            other.m_image = VK_NULL_HANDLE;
            other.m_format = vk::Format::eUndefined;
            other.m_extent = vk::Extent2D(0, 0);
        }

        DepthBuffer& DepthBuffer::operator=(DepthBuffer&& other) noexcept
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

                other.m_allocator = nullptr;
                other.m_device = nullptr;
                other.m_allocation = nullptr;
                other.m_image = VK_NULL_HANDLE;
                other.m_format = vk::Format::eUndefined;
                other.m_extent = vk::Extent2D(0, 0);
            }

            return *this;
        }

        void DepthBuffer::Create(
            Allocator* allocator,
            Device* device,
            vk::Extent2D extent,
            vk::Format format)
        {
            Release();

            if (!allocator || !allocator->IsValid())
                throw std::runtime_error("Cannot create a Vulkan depth buffer without a memory allocator");
            if (!device || !device->GetDevice())
                throw std::runtime_error("Cannot create a Vulkan depth buffer without a logical device");
            if (format == vk::Format::eUndefined)
                throw std::runtime_error("Cannot create a Vulkan depth buffer with an undefined format");
            if (extent.width == 0 || extent.height == 0)
                throw std::runtime_error("Cannot create an empty Vulkan depth buffer");

            m_allocator = allocator->GetAllocator();
            m_device = device;
            m_format = format;
            m_extent = extent;

            VkImageCreateInfo imageInfo{};
            imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
            imageInfo.imageType = VK_IMAGE_TYPE_2D;
            imageInfo.format = static_cast<VkFormat>(m_format);
            imageInfo.extent = VkExtent3D{extent.width, extent.height, 1};
            imageInfo.mipLevels = 1;
            imageInfo.arrayLayers = 1;
            imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
            imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
            imageInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
            imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
            imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

            VmaAllocationCreateInfo allocationInfo{};
            allocationInfo.usage = VMA_MEMORY_USAGE_AUTO;
            allocationInfo.requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;

            const VkResult result = vmaCreateImage(
                m_allocator, &imageInfo, &allocationInfo, &m_image, &m_allocation, nullptr);
            if (result != VK_SUCCESS)
            {
                m_image = VK_NULL_HANDLE;
                m_allocation = nullptr;
                ThrowVmaError("Creating a Vulkan depth image", result);
            }

            try
            {
                vk::ImageViewCreateInfo viewInfo;
                viewInfo.image = static_cast<vk::Image>(m_image);
                viewInfo.viewType = vk::ImageViewType::e2D;
                viewInfo.format = m_format;
                viewInfo.components.r = vk::ComponentSwizzle::eIdentity;
                viewInfo.components.g = vk::ComponentSwizzle::eIdentity;
                viewInfo.components.b = vk::ComponentSwizzle::eIdentity;
                viewInfo.components.a = vk::ComponentSwizzle::eIdentity;
                viewInfo.subresourceRange = vk::ImageSubresourceRange(
                    GetAspectMask(), 0, 1, 0, 1);

                m_imageView = vk::raii::ImageView(*device->GetDevice(), viewInfo);

                vk::CommandPoolCreateInfo poolInfo;
                poolInfo.flags = vk::CommandPoolCreateFlagBits::eTransient;
                poolInfo.queueFamilyIndex = device->GetGraphicsQueueFamilyIndex();
                vk::raii::CommandPool commandPool(*device->GetDevice(), poolInfo);

                vk::CommandBufferAllocateInfo allocateInfo;
                allocateInfo.commandPool = static_cast<vk::CommandPool>(commandPool);
                allocateInfo.level = vk::CommandBufferLevel::ePrimary;
                allocateInfo.commandBufferCount = 1;
                vk::raii::CommandBuffers commandBuffers(*device->GetDevice(), allocateInfo);

                vk::raii::CommandBuffer& commandBuffer = commandBuffers.front();

                vk::CommandBufferBeginInfo beginInfo;
                beginInfo.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit;
                commandBuffer.begin(beginInfo);

                vk::ImageMemoryBarrier2 barrier;
                barrier.srcStageMask = vk::PipelineStageFlagBits2::eTopOfPipe;
                barrier.srcAccessMask = {};
                barrier.dstStageMask =
                    vk::PipelineStageFlagBits2::eEarlyFragmentTests |
                    vk::PipelineStageFlagBits2::eLateFragmentTests;
                barrier.dstAccessMask =
                    vk::AccessFlagBits2::eDepthStencilAttachmentRead |
                    vk::AccessFlagBits2::eDepthStencilAttachmentWrite;
                barrier.oldLayout = vk::ImageLayout::eUndefined;
                barrier.newLayout = vk::ImageLayout::eDepthStencilAttachmentOptimal;
                barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                barrier.image = static_cast<vk::Image>(m_image);
                barrier.subresourceRange = vk::ImageSubresourceRange(
                    GetAspectMask(), 0, 1, 0, 1);

                vk::DependencyInfo dependencyInfo;
                dependencyInfo.imageMemoryBarrierCount = 1;
                dependencyInfo.pImageMemoryBarriers = &barrier;
                commandBuffer.pipelineBarrier2(dependencyInfo);

                commandBuffer.end();

                vk::raii::Fence fence = device->GetDevice()->createFence({});

                vk::SubmitInfo submitInfo;
                submitInfo.commandBufferCount = 1;
                submitInfo.pCommandBuffers = &*commandBuffer;
                device->GetGraphicsQueue()->submit(submitInfo, *fence);

                const vk::Result waitResult = device->GetDevice()->waitForFences(
                    *fence, vk::True, std::numeric_limits<uint64_t>::max());
                if (waitResult != vk::Result::eSuccess)
                    throw std::runtime_error("Failed to wait for the Vulkan depth buffer transition");
            }
            catch (...)
            {
                Release();
                throw;
            }

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan " + std::to_string(m_extent.width) + "x" +
                std::to_string(m_extent.height) + " depth buffer (" + vk::to_string(m_format) + ")");
#endif
        }

        void DepthBuffer::Release() noexcept
        {
            m_imageView.clear();

            if (m_image != VK_NULL_HANDLE && m_allocator)
                vmaDestroyImage(m_allocator, m_image, m_allocation);

            m_allocator = nullptr;
            m_device = nullptr;
            m_allocation = nullptr;
            m_image = VK_NULL_HANDLE;
            m_format = vk::Format::eUndefined;
            m_extent = vk::Extent2D(0, 0);
        }

        vk::ImageAspectFlags DepthBuffer::GetAspectMask() const noexcept
        {
            return HasStencilComponent(m_format)
                ? vk::ImageAspectFlagBits::eDepth | vk::ImageAspectFlagBits::eStencil
                : vk::ImageAspectFlagBits::eDepth;
        }

        vk::Format DepthBuffer::FindSupportedFormat(
            const vk::raii::PhysicalDevice& physicalDevice,
            const std::vector<vk::Format>& candidates,
            vk::ImageTiling tiling,
            vk::FormatFeatureFlags features)
        {
            for (const vk::Format format : candidates)
            {
                const vk::FormatProperties properties = physicalDevice.getFormatProperties(format);

                if (tiling == vk::ImageTiling::eLinear &&
                    (properties.linearTilingFeatures & features) == features)
                    return format;

                if (tiling == vk::ImageTiling::eOptimal &&
                    (properties.optimalTilingFeatures & features) == features)
                    return format;
            }

            throw std::runtime_error("Failed to find a supported Vulkan depth format");
        }

        vk::Format DepthBuffer::FindDepthFormat(const vk::raii::PhysicalDevice& physicalDevice)
        {
            return FindSupportedFormat(
                physicalDevice,
                {
                    vk::Format::eD32Sfloat,
                    vk::Format::eD16Unorm
                },
                vk::ImageTiling::eOptimal,
                vk::FormatFeatureFlagBits::eDepthStencilAttachment);
        }

        bool DepthBuffer::HasStencilComponent(vk::Format format) noexcept
        {
            return format == vk::Format::eD32SfloatS8Uint ||
                   format == vk::Format::eD24UnormS8Uint ||
                   format == vk::Format::eD16UnormS8Uint;
        }
    }
}