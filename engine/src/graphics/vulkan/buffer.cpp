#define VMA_IMPLEMENTATION

#include <volk.h>

#include "singularity/graphics/vulkan/buffer.h"
#include "singularity/utils/logger.h"

#include <vk_mem_alloc.h>

#include <cstring>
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
                throw std::runtime_error(std::string(operation) + " failed with Vulkan result " + std::to_string(result));
            }
        }

        Allocator::Allocator(Instance* instance, PhysicalDevice* physicalDevice, Device* device)
        {
            if (!instance || !instance->GetInstance())
                throw std::runtime_error("Cannot create a Vulkan memory allocator without an instance");
            if (!physicalDevice || !physicalDevice->GetDevice())
                throw std::runtime_error("Cannot create a Vulkan memory allocator without a physical device");
            if (!device || !device->GetDevice())
                throw std::runtime_error("Cannot create a Vulkan memory allocator without a logical device");

            VmaAllocatorCreateInfo createInfo{};
            createInfo.instance = static_cast<VkInstance>(**instance->GetInstance());
            createInfo.physicalDevice = static_cast<VkPhysicalDevice>(**physicalDevice->GetDevice());
            createInfo.device = static_cast<VkDevice>(**device->GetDevice());
            createInfo.vulkanApiVersion = VK_API_VERSION_1_4;

            VmaVulkanFunctions vulkanFunctions{};
            const VkResult importResult = vmaImportVulkanFunctionsFromVolk(&createInfo, &vulkanFunctions);
            if (importResult != VK_SUCCESS)
                ThrowVmaError("Importing Vulkan functions for VMA", importResult);
            createInfo.pVulkanFunctions = &vulkanFunctions;

            const VkResult result = vmaCreateAllocator(&createInfo, &m_allocator);
            if (result != VK_SUCCESS)
                ThrowVmaError("Creating Vulkan memory allocator", result);

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan memory allocator");
#endif
        }

        Allocator::~Allocator()
        {
            if (m_allocator)
                vmaDestroyAllocator(m_allocator);
        }

        Allocator::Allocator(Allocator&& other) noexcept
            : m_allocator(other.m_allocator)
        {
            other.m_allocator = nullptr;
        }

        Allocator& Allocator::operator=(Allocator&& other) noexcept
        {
            if (this != &other)
            {
                if (m_allocator)
                    vmaDestroyAllocator(m_allocator);

                m_allocator = other.m_allocator;
                other.m_allocator = nullptr;
            }

            return *this;
        }

        Buffer::Buffer(const CreateInfo& createInfo)
            : m_allocator(createInfo.allocator ? createInfo.allocator->GetAllocator() : nullptr),
              m_device(createInfo.device),
              m_size(createInfo.size),
              m_usage(createInfo.usage)
        {
            if (!m_allocator)
                throw std::runtime_error("Cannot create a Vulkan buffer without a memory allocator");
            if (!m_device || !m_device->GetDevice())
                throw std::runtime_error("Cannot create a Vulkan buffer without a logical device");
            if (m_size == 0)
                throw std::runtime_error("Cannot create an empty Vulkan buffer");

            const bool hostVisible = createInfo.memoryUsage == MemoryUsage::eHostVisible;
            if (!hostVisible && !createInfo.initialData)
                throw std::runtime_error("Cannot create a device-local Vulkan buffer without initial data");

            VkBufferCreateInfo bufferInfo{};
            bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
            bufferInfo.size = static_cast<VkDeviceSize>(m_size);
            bufferInfo.usage = static_cast<VkBufferUsageFlags>(
                createInfo.usage | vk::BufferUsageFlagBits::eTransferDst);
            bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

            VmaAllocationCreateInfo allocationInfo{};
            allocationInfo.usage = VMA_MEMORY_USAGE_AUTO;
            if (hostVisible)
            {
                allocationInfo.flags =
                    VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
                    VMA_ALLOCATION_CREATE_MAPPED_BIT;
                allocationInfo.requiredFlags =
                    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                    VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
            }
            else
            {
                allocationInfo.requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
            }

            VmaAllocationInfo allocationResult{};
            const VkResult result = vmaCreateBuffer(
                m_allocator, &bufferInfo, &allocationInfo, &m_buffer, &m_allocation, &allocationResult);
            if (result != VK_SUCCESS)
            {
                m_buffer = VK_NULL_HANDLE;
                m_allocation = nullptr;
                ThrowVmaError("Creating Vulkan buffer", result);
            }

            if (hostVisible)
            {
                m_mappedData = allocationResult.pMappedData;
                if (!m_mappedData)
                {
                    Release();
                    throw std::runtime_error("Failed to persistently map a Vulkan host-visible buffer");
                }

                if (createInfo.initialData)
                    std::memcpy(m_mappedData, createInfo.initialData, static_cast<size_t>(m_size));
            }
            else
            {
                try
                {
                    Upload(createInfo.initialData);
                }
                catch (...)
                {
                    Release();
                    throw;
                }
            }

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan buffer of " + std::to_string(m_size) + " bytes");
#endif
        }

        Buffer::~Buffer()
        {
            Release();
        }

        Buffer::Buffer(Buffer&& other) noexcept
            : m_allocator(other.m_allocator),
              m_device(other.m_device),
              m_allocation(other.m_allocation),
              m_buffer(other.m_buffer),
              m_size(other.m_size),
              m_usage(other.m_usage),
              m_mappedData(other.m_mappedData)
        {
            other.m_allocator = nullptr;
            other.m_device = nullptr;
            other.m_allocation = nullptr;
            other.m_buffer = VK_NULL_HANDLE;
            other.m_size = 0;
            other.m_usage = {};
            other.m_mappedData = nullptr;
        }

        Buffer& Buffer::operator=(Buffer&& other) noexcept
        {
            if (this != &other)
            {
                Release();

                m_allocator = other.m_allocator;
                m_device = other.m_device;
                m_allocation = other.m_allocation;
                m_buffer = other.m_buffer;
                m_size = other.m_size;
                m_usage = other.m_usage;
                m_mappedData = other.m_mappedData;

                other.m_allocator = nullptr;
                other.m_device = nullptr;
                other.m_allocation = nullptr;
                other.m_buffer = VK_NULL_HANDLE;
                other.m_size = 0;
                other.m_usage = {};
                other.m_mappedData = nullptr;
            }

            return *this;
        }

        void Buffer::Release() noexcept
        {
            if (m_buffer != VK_NULL_HANDLE && m_allocator)
                vmaDestroyBuffer(m_allocator, m_buffer, m_allocation);

            m_allocator = nullptr;
            m_device = nullptr;
            m_allocation = nullptr;
            m_buffer = VK_NULL_HANDLE;
            m_size = 0;
            m_usage = {};
            m_mappedData = nullptr;
        }

        void Buffer::Upload(const void* data)
        {
            VkBufferCreateInfo stagingInfo{};
            stagingInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
            stagingInfo.size = static_cast<VkDeviceSize>(m_size);
            stagingInfo.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
            stagingInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

            VmaAllocationCreateInfo stagingAllocationInfo{};
            stagingAllocationInfo.usage = VMA_MEMORY_USAGE_AUTO;
            stagingAllocationInfo.flags =
                VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
            stagingAllocationInfo.requiredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;

            VkBuffer stagingBuffer = VK_NULL_HANDLE;
            VmaAllocation stagingAllocation = nullptr;
            VmaAllocationInfo mappedInfo{};
            const VkResult result = vmaCreateBuffer(
                m_allocator, &stagingInfo, &stagingAllocationInfo, &stagingBuffer, &stagingAllocation, &mappedInfo);
            if (result != VK_SUCCESS)
                ThrowVmaError("Creating staging buffer", result);

            if (!mappedInfo.pMappedData)
            {
                vmaDestroyBuffer(m_allocator, stagingBuffer, stagingAllocation);
                throw std::runtime_error("Failed to map the Vulkan staging buffer");
            }

            std::memcpy(mappedInfo.pMappedData, data, static_cast<size_t>(m_size));

            const VkResult flushResult = vmaFlushAllocation(m_allocator, stagingAllocation, 0, m_size);
            if (flushResult != VK_SUCCESS)
            {
                vmaDestroyBuffer(m_allocator, stagingBuffer, stagingAllocation);
                ThrowVmaError("Flushing staging buffer", flushResult);
            }

            try
            {
                CopyToDevice(stagingBuffer);
            }
            catch (...)
            {
                vmaDestroyBuffer(m_allocator, stagingBuffer, stagingAllocation);
                throw;
            }

            vmaDestroyBuffer(m_allocator, stagingBuffer, stagingAllocation);

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Uploaded " + std::to_string(m_size) + " bytes through a Vulkan staging buffer");
#endif
        }

        void Buffer::CopyToDevice(VkBuffer stagingBuffer) const
        {
            vk::CommandPoolCreateInfo poolInfo;
            poolInfo.flags = vk::CommandPoolCreateFlagBits::eTransient;
            poolInfo.queueFamilyIndex = m_device->GetGraphicsQueueFamilyIndex();
            vk::raii::CommandPool commandPool(*m_device->GetDevice(), poolInfo);

            vk::CommandBufferAllocateInfo allocateInfo;
            allocateInfo.commandPool = static_cast<vk::CommandPool>(commandPool);
            allocateInfo.level = vk::CommandBufferLevel::ePrimary;
            allocateInfo.commandBufferCount = 1;
            vk::raii::CommandBuffers commandBuffers(*m_device->GetDevice(), allocateInfo);

            const vk::Buffer source = static_cast<vk::Buffer>(stagingBuffer);
            const vk::Buffer destination = static_cast<vk::Buffer>(m_buffer);
            vk::raii::CommandBuffer& commandBuffer = commandBuffers.front();

            vk::CommandBufferBeginInfo beginInfo;
            beginInfo.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit;
            commandBuffer.begin(beginInfo);

            vk::BufferCopy copyRegion(0, 0, m_size);
            commandBuffer.copyBuffer(source, destination, copyRegion);

            const bool isIndexBuffer =
                (static_cast<VkBufferUsageFlags>(m_usage) & VK_BUFFER_USAGE_INDEX_BUFFER_BIT) != 0;

            vk::BufferMemoryBarrier2 bufferBarrier;
            bufferBarrier.srcStageMask = vk::PipelineStageFlagBits2::eTransfer;
            bufferBarrier.srcAccessMask = vk::AccessFlagBits2::eTransferWrite;
            bufferBarrier.dstStageMask = isIndexBuffer
                ? vk::PipelineStageFlagBits2::eIndexInput
                : vk::PipelineStageFlagBits2::eVertexInput;
            bufferBarrier.dstAccessMask = isIndexBuffer
                ? vk::AccessFlagBits2::eIndexRead
                : vk::AccessFlagBits2::eVertexAttributeRead;
            bufferBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            bufferBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            bufferBarrier.buffer = destination;
            bufferBarrier.offset = 0;
            bufferBarrier.size = m_size;

            vk::DependencyInfo dependencyInfo;
            dependencyInfo.bufferMemoryBarrierCount = 1;
            dependencyInfo.pBufferMemoryBarriers = &bufferBarrier;
            commandBuffer.pipelineBarrier2(dependencyInfo);

            commandBuffer.end();

            vk::raii::Fence fence = m_device->GetDevice()->createFence({});

            vk::SubmitInfo submitInfo;
            submitInfo.commandBufferCount = 1;
            submitInfo.pCommandBuffers = &*commandBuffer;
            m_device->GetGraphicsQueue()->submit(submitInfo, *fence);

            const vk::Result waitResult = m_device->GetDevice()->waitForFences(
                *fence, vk::True, std::numeric_limits<uint64_t>::max());
            if (waitResult != vk::Result::eSuccess)
                throw std::runtime_error("Failed to wait for the staging buffer upload");
        }
    }
}
