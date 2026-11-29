#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>

#include "devices.h"
#include "instance.h"

#include <cstdint>

struct VmaAllocator_T;
struct VmaAllocation_T;

using VmaAllocator = VmaAllocator_T*;
using VmaAllocation = VmaAllocation_T*;

namespace Singularity
{
    namespace Vulkan
    {
        class SINGULARITY_EXPORT Allocator
        {
        public:
            Allocator() noexcept = default;
            Allocator(Instance* instance, PhysicalDevice* physicalDevice, Device* device);
            ~Allocator();

            Allocator(const Allocator&) = delete;
            Allocator& operator=(const Allocator&) = delete;
            Allocator(Allocator&& other) noexcept;
            Allocator& operator=(Allocator&& other) noexcept;

            [[nodiscard]] VmaAllocator GetAllocator() const noexcept { return m_allocator; }
            [[nodiscard]] bool IsValid() const noexcept { return m_allocator != nullptr; }
            explicit operator bool() const noexcept { return IsValid(); }
        private:
            VmaAllocator m_allocator = nullptr;
        };

        class SINGULARITY_EXPORT Buffer
        {
        public:
            enum class MemoryUsage
            {
                eDeviceLocal,
                eHostVisible
            };

            struct CreateInfo
            {
                Allocator* allocator = nullptr;
                Device* device = nullptr;
                vk::DeviceSize size = 0;
                vk::BufferUsageFlags usage = {};
                const void* initialData = nullptr;
                MemoryUsage memoryUsage = MemoryUsage::eDeviceLocal;
            };

            Buffer() noexcept = default;
            virtual ~Buffer();

            Buffer(const Buffer&) = delete;
            Buffer& operator=(const Buffer&) = delete;
            Buffer(Buffer&& other) noexcept;
            Buffer& operator=(Buffer&& other) noexcept;

            [[nodiscard]] vk::Buffer GetBuffer() const noexcept { return static_cast<vk::Buffer>(m_buffer); }
            [[nodiscard]] vk::DeviceSize GetSize() const noexcept { return m_size; }
            [[nodiscard]] void* GetMappedData() const noexcept { return m_mappedData; }
            [[nodiscard]] bool IsMapped() const noexcept { return m_mappedData != nullptr; }
            [[nodiscard]] bool IsValid() const noexcept { return m_buffer != VK_NULL_HANDLE; }

            explicit Buffer(const CreateInfo& createInfo);
        protected:
            void Release() noexcept;
        private:
            void Upload(const void* data);
            void CopyToDevice(VkBuffer stagingBuffer) const;

            VmaAllocator m_allocator = nullptr;
            Device* m_device = nullptr;
            VmaAllocation m_allocation = nullptr;
            VkBuffer m_buffer = VK_NULL_HANDLE;
            vk::DeviceSize m_size = 0;
            vk::BufferUsageFlags m_usage = {};
            void* m_mappedData = nullptr;
        };
    }
}
