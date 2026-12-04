#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>
#include "buffer.h"
#include "devices.h"
#include "sync.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace Singularity
{
    namespace Vulkan
    {
        class Texture;
        class Sampler;

        struct SINGULARITY_EXPORT DescriptorBindingCreateInfo
        {
            uint32_t binding = 0;
            vk::DescriptorType type = vk::DescriptorType::eUniformBuffer;
            uint32_t descriptorCount = 1;
            vk::ShaderStageFlags stageFlags = vk::ShaderStageFlagBits::eVertex;
        };

        struct SINGULARITY_EXPORT UniformBufferCreateInfo
        {
            Allocator* allocator = nullptr;
            Device* device = nullptr;
            vk::DeviceSize size = 0;
            vk::BufferUsageFlags usage = vk::BufferUsageFlagBits::eUniformBuffer;
            uint32_t frameCount = MaxFramesInFlight;
        };

        class SINGULARITY_EXPORT UniformBuffer
        {
        public:
            UniformBuffer() = default;
            explicit UniformBuffer(const UniformBufferCreateInfo& createInfo);
            ~UniformBuffer() = default;

            UniformBuffer(const UniformBuffer&) = delete;
            UniformBuffer& operator=(const UniformBuffer&) = delete;
            UniformBuffer(UniformBuffer&&) noexcept = default;
            UniformBuffer& operator=(UniformBuffer&&) noexcept = default;

            void Update(uint32_t frameIndex, const void* data, vk::DeviceSize size);
            void UpdateAt(uint32_t frameIndex,
                          vk::DeviceSize offset,
                          const void* data,
                          vk::DeviceSize size);
            void Update(const void* data, vk::DeviceSize size) { Update(0, data, size); }

            template <typename T>
            void Update(uint32_t frameIndex, const T& data)
            {
                Update(frameIndex, &data, static_cast<vk::DeviceSize>(sizeof(T)));
            }

            template <typename T>
            void Update(const T& data)
            {
                Update(0, data);
            }

            [[nodiscard]] uint32_t GetFrameCount() const noexcept
            {
                return static_cast<uint32_t>(m_buffers.size());
            }
            [[nodiscard]] vk::DeviceSize GetSize() const noexcept { return m_size; }
            [[nodiscard]] vk::Buffer GetBuffer(uint32_t frameIndex = 0) const;
            [[nodiscard]] bool IsValid(uint32_t frameIndex = 0) const;
        private:
            std::vector<Buffer> m_buffers;
            vk::DeviceSize m_size = 0;
        };

        class SINGULARITY_EXPORT UniformDescriptorSetLayout
        {
        public:
            UniformDescriptorSetLayout();
            explicit UniformDescriptorSetLayout(
                Device* device,
                std::vector<DescriptorBindingCreateInfo> bindings = {});
            ~UniformDescriptorSetLayout() = default;

            UniformDescriptorSetLayout(const UniformDescriptorSetLayout&) = delete;
            UniformDescriptorSetLayout& operator=(const UniformDescriptorSetLayout&) = delete;
            UniformDescriptorSetLayout(UniformDescriptorSetLayout&&) noexcept = default;
            UniformDescriptorSetLayout& operator=(UniformDescriptorSetLayout&&) noexcept = default;

            [[nodiscard]] static DescriptorBindingCreateInfo DefaultUniformBinding();
            [[nodiscard]] static DescriptorBindingCreateInfo DefaultTextureBinding(
                uint32_t binding = 1,
                vk::ShaderStageFlags stageFlags = vk::ShaderStageFlagBits::eFragment);
            [[nodiscard]] const std::vector<DescriptorBindingCreateInfo>& GetBindings() const noexcept
            {
                return m_bindings;
            }
            [[nodiscard]] vk::raii::DescriptorSetLayout* GetDescriptorSetLayout() { return &m_descriptorSetLayout; }
            [[nodiscard]] const vk::raii::DescriptorSetLayout* GetDescriptorSetLayout() const { return &m_descriptorSetLayout; }
        private:
            std::vector<DescriptorBindingCreateInfo> m_bindings;
            vk::raii::DescriptorSetLayout m_descriptorSetLayout = nullptr;
        };

        class SINGULARITY_EXPORT UniformDescriptorSet
        {
        public:
            UniformDescriptorSet() = default;
            UniformDescriptorSet(Device* device,
                                 const UniformDescriptorSetLayout* layout,
                                 uint32_t frameCount = MaxFramesInFlight);
            UniformDescriptorSet(Device* device,
                                 const UniformDescriptorSetLayout* layout,
                                 vk::DescriptorPool descriptorPool,
                                 uint32_t frameCount = MaxFramesInFlight);
            ~UniformDescriptorSet() = default;

            UniformDescriptorSet(const UniformDescriptorSet&) = delete;
            UniformDescriptorSet& operator=(const UniformDescriptorSet&) = delete;
            UniformDescriptorSet(UniformDescriptorSet&&) noexcept = default;
            UniformDescriptorSet& operator=(UniformDescriptorSet&&) noexcept = default;

            void BindBuffer(uint32_t binding,
                            const UniformBuffer* buffer,
                            uint32_t arrayElement = 0,
                            vk::DeviceSize offset = 0,
                            vk::DeviceSize range = vk::WholeSize);

            void BindTexture(uint32_t binding,
                             const Texture* texture,
                             const Sampler* sampler,
                             uint32_t arrayElement = 0);

            [[nodiscard]] vk::DescriptorSet GetDescriptorSet(uint32_t frameIndex = 0) const;
            [[nodiscard]] uint32_t GetFrameCount() const noexcept
            {
                return static_cast<uint32_t>(m_descriptorSets.size());
            }
        private:
            void Initialize(vk::DescriptorPool externalPool, uint32_t frameCount);

            Device* m_device = nullptr;
            const UniformDescriptorSetLayout* m_layout = nullptr;
            vk::raii::DescriptorPool m_descriptorPool = nullptr;
            vk::DescriptorPool m_externalPool = nullptr;
            std::vector<vk::raii::DescriptorSet> m_descriptorSets;
        };
    }
}