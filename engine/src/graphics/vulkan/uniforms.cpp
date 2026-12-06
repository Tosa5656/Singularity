#include "singularity/graphics/vulkan/uniforms.h"
#include "singularity/graphics/vulkan/texture.h"
#include "singularity/utils/logger.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>

namespace Singularity
{
    namespace Vulkan
    {
        UniformBuffer::UniformBuffer(const UniformBufferCreateInfo& createInfo)
            : m_size(createInfo.size)
        {
            if (createInfo.size == 0)
                throw std::runtime_error("Cannot create an empty Vulkan uniform buffer");
            if (createInfo.frameCount == 0)
                throw std::runtime_error("Cannot create a uniform buffer without frames");

            const Buffer::CreateInfo bufferCreateInfo{
                createInfo.allocator,
                createInfo.device,
                createInfo.size,
                createInfo.usage,
                nullptr,
                Buffer::MemoryUsage::eHostVisible
            };

            m_buffers.reserve(createInfo.frameCount);
            for (uint32_t i = 0; i < createInfo.frameCount; ++i)
                m_buffers.emplace_back(bufferCreateInfo);

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created " + std::to_string(createInfo.frameCount) +
                " Vulkan uniform buffer(s) of " + std::to_string(createInfo.size) + " bytes each");
#endif
        }

        void UniformBuffer::Update(uint32_t frameIndex, const void* data, vk::DeviceSize size)
        {
            UpdateAt(frameIndex, 0, data, size);
        }

        void UniformBuffer::UpdateAt(uint32_t frameIndex,
                                     vk::DeviceSize offset,
                                     const void* data,
                                     vk::DeviceSize size)
        {
            if (frameIndex >= m_buffers.size())
                throw std::out_of_range("Uniform buffer frame index is out of range");
            if (!data)
                throw std::runtime_error("Cannot update a uniform buffer with null data");
            if (offset > m_size || size > m_size - offset)
                throw std::runtime_error("Uniform data is larger than the uniform buffer");

            void* mappedData = m_buffers[frameIndex].GetMappedData();
            if (!mappedData)
                throw std::runtime_error("Cannot update an unmapped Vulkan uniform buffer");

            std::memcpy(static_cast<std::byte*>(mappedData) + offset, data, static_cast<size_t>(size));
        }

        vk::Buffer UniformBuffer::GetBuffer(uint32_t frameIndex) const
        {
            if (frameIndex >= m_buffers.size())
                throw std::out_of_range("Uniform buffer frame index is out of range");

            return m_buffers[frameIndex].GetBuffer();
        }

        bool UniformBuffer::IsValid(uint32_t frameIndex) const
        {
            return frameIndex < m_buffers.size() && m_buffers[frameIndex].IsValid();
        }

        DescriptorBindingCreateInfo UniformDescriptorSetLayout::DefaultUniformBinding()
        {
            return DescriptorBindingCreateInfo{
                0,
                vk::DescriptorType::eUniformBufferDynamic,
                1,
                vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment
            };
        }

        DescriptorBindingCreateInfo UniformDescriptorSetLayout::DefaultTextureBinding(
            uint32_t binding,
            vk::ShaderStageFlags stageFlags)
        {
            return DescriptorBindingCreateInfo{
                binding,
                vk::DescriptorType::eCombinedImageSampler,
                1,
                stageFlags
            };
        }

        UniformDescriptorSetLayout::UniformDescriptorSetLayout() = default;

        UniformDescriptorSetLayout::UniformDescriptorSetLayout(
            Device* device,
            std::vector<DescriptorBindingCreateInfo> bindings)
        {
            if (!device || !device->GetDevice())
                throw std::runtime_error("Cannot create a descriptor set layout without a logical device");

            m_bindings = bindings.empty() ? std::vector<DescriptorBindingCreateInfo>{DefaultUniformBinding()}
                                          : std::move(bindings);
            if (m_bindings.empty())
                throw std::runtime_error("Cannot create a descriptor set layout without bindings");

            std::vector<vk::DescriptorSetLayoutBinding> vkBindings;
            vkBindings.reserve(m_bindings.size());

            for (const DescriptorBindingCreateInfo& binding : m_bindings)
            {
                if (std::ranges::any_of(vkBindings, [&](const vk::DescriptorSetLayoutBinding& existing) {
                        return existing.binding == binding.binding;
                    }))
                {
                    throw std::runtime_error("Duplicate descriptor binding index in descriptor set layout");
                }
                if (binding.descriptorCount == 0)
                    throw std::runtime_error("Descriptor binding descriptorCount must be greater than zero");

                vk::DescriptorSetLayoutBinding vkBinding;
                vkBinding.binding = binding.binding;
                vkBinding.descriptorType = binding.type;
                vkBinding.descriptorCount = binding.descriptorCount;
                vkBinding.stageFlags = binding.stageFlags;
                vkBindings.push_back(vkBinding);
            }

            vk::DescriptorSetLayoutCreateInfo layoutInfo;
            layoutInfo.bindingCount = static_cast<uint32_t>(vkBindings.size());
            layoutInfo.pBindings = vkBindings.data();

            m_descriptorSetLayout = vk::raii::DescriptorSetLayout(*device->GetDevice(), layoutInfo);

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created Vulkan descriptor set layout with " +
                std::to_string(m_bindings.size()) + " binding(s)");
#endif
        }

        UniformDescriptorSet::UniformDescriptorSet(Device* device,
                                                   const UniformDescriptorSetLayout* layout,
                                                   uint32_t frameCount)
            : m_device(device),
              m_layout(layout)
        {
            Initialize(nullptr, frameCount);
        }

        UniformDescriptorSet::UniformDescriptorSet(Device* device,
                                                   const UniformDescriptorSetLayout* layout,
                                                   vk::DescriptorPool descriptorPool,
                                                   uint32_t frameCount)
            : m_device(device),
              m_layout(layout)
        {
            Initialize(descriptorPool, frameCount);
        }

        void UniformDescriptorSet::Initialize(vk::DescriptorPool externalPool, uint32_t frameCount)
        {
            if (!m_device || !m_device->GetDevice())
                throw std::runtime_error("Cannot create a descriptor set without a logical device");
            if (!m_layout || !**m_layout->GetDescriptorSetLayout())
                throw std::runtime_error("Cannot create a descriptor set without a descriptor set layout");
            if (frameCount == 0)
                throw std::runtime_error("Cannot create a descriptor set without frames");

            std::map<vk::DescriptorType, uint32_t> descriptorCounts;
            for (const DescriptorBindingCreateInfo& binding : m_layout->GetBindings())
                descriptorCounts[binding.type] += binding.descriptorCount * frameCount;

            vk::DescriptorPool poolHandle = externalPool;
            if (!poolHandle)
            {
                std::vector<vk::DescriptorPoolSize> poolSizes;
                poolSizes.reserve(descriptorCounts.size());
                for (const auto& [type, count] : descriptorCounts)
                {
                    vk::DescriptorPoolSize poolSize;
                    poolSize.type = type;
                    poolSize.descriptorCount = count;
                    poolSizes.push_back(poolSize);
                }

                vk::DescriptorPoolCreateInfo poolInfo;
                poolInfo.flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet;
                poolInfo.maxSets = frameCount;
                poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
                poolInfo.pPoolSizes = poolSizes.data();

                m_descriptorPool = vk::raii::DescriptorPool(*m_device->GetDevice(), poolInfo);
                poolHandle = static_cast<vk::DescriptorPool>(m_descriptorPool);
            }

            m_externalPool = poolHandle;

            const vk::DescriptorSetLayout layoutHandle = **m_layout->GetDescriptorSetLayout();
            const std::vector<vk::DescriptorSetLayout> layouts(frameCount, layoutHandle);

            vk::DescriptorSetAllocateInfo allocateInfo;
            allocateInfo.descriptorPool = poolHandle;
            allocateInfo.descriptorSetCount = frameCount;
            allocateInfo.pSetLayouts = layouts.data();

            vk::raii::DescriptorSets descriptorSets(*m_device->GetDevice(), allocateInfo);
            m_descriptorSets = std::move(descriptorSets);

#ifndef NDEBUG
            Utils::Logger::LogInfo("Vulkan", "Created " + std::to_string(frameCount) + " Vulkan descriptor set(s)");
#endif
        }

        void UniformDescriptorSet::BindBuffer(uint32_t binding,
                                              const UniformBuffer* buffer,
                                              uint32_t arrayElement,
                                              vk::DeviceSize offset,
                                              vk::DeviceSize range)
        {
            if (!m_device || !m_device->GetDevice() || m_descriptorSets.empty())
                throw std::runtime_error("Cannot bind a buffer to an uninitialized descriptor set");
            if (!buffer)
                throw std::runtime_error("Cannot bind a null uniform buffer to a descriptor set");
            if (!m_layout)
                throw std::runtime_error("Cannot bind a buffer without a descriptor set layout");

            const DescriptorBindingCreateInfo* bindingInfo = nullptr;
            for (const DescriptorBindingCreateInfo& candidate : m_layout->GetBindings())
            {
                if (candidate.binding == binding)
                {
                    bindingInfo = &candidate;
                    break;
                }
            }
            if (!bindingInfo)
                throw std::runtime_error("Descriptor binding is not declared in the layout");
            if (bindingInfo->type != vk::DescriptorType::eUniformBuffer &&
                bindingInfo->type != vk::DescriptorType::eStorageBuffer &&
                bindingInfo->type != vk::DescriptorType::eUniformBufferDynamic &&
                bindingInfo->type != vk::DescriptorType::eStorageBufferDynamic)
            {
                throw std::runtime_error("Declared descriptor binding is not a buffer binding");
            }
            if (arrayElement >= bindingInfo->descriptorCount)
                throw std::runtime_error("Descriptor array element is out of range");

            const uint32_t frameCount = static_cast<uint32_t>(m_descriptorSets.size());
            if (buffer->GetFrameCount() < frameCount)
                throw std::runtime_error("Uniform buffer has fewer frames than the descriptor set");

            for (uint32_t frameIndex = 0; frameIndex < frameCount; ++frameIndex)
            {
                if (!buffer->IsValid(frameIndex))
                    throw std::runtime_error("Cannot bind an invalid uniform buffer to a descriptor set");

                vk::DescriptorBufferInfo bufferInfo;
                bufferInfo.buffer = buffer->GetBuffer(frameIndex);
                bufferInfo.offset = offset;
                bufferInfo.range = range;

                vk::WriteDescriptorSet descriptorWrite;
                descriptorWrite.dstSet = *m_descriptorSets[frameIndex];
                descriptorWrite.dstBinding = binding;
                descriptorWrite.dstArrayElement = arrayElement;
                descriptorWrite.descriptorType = bindingInfo->type;
                descriptorWrite.descriptorCount = 1;
                descriptorWrite.pBufferInfo = &bufferInfo;

                m_device->GetDevice()->updateDescriptorSets(descriptorWrite, {});
            }
        }

        void UniformDescriptorSet::BindTexture(uint32_t binding,
                                               const Texture* texture,
                                               const Sampler* sampler,
                                               uint32_t arrayElement)
        {
            if (!m_device || !m_device->GetDevice() || m_descriptorSets.empty())
                throw std::runtime_error("Cannot bind a texture to an uninitialized descriptor set");
            if (!texture || !texture->IsValid())
                throw std::runtime_error("Cannot bind an invalid texture to a descriptor set");
            if (!sampler || !sampler->IsValid())
                throw std::runtime_error("Cannot bind an invalid sampler to a descriptor set");
            if (!m_layout)
                throw std::runtime_error("Cannot bind a texture without a descriptor set layout");

            const DescriptorBindingCreateInfo* bindingInfo = nullptr;
            for (const DescriptorBindingCreateInfo& candidate : m_layout->GetBindings())
            {
                if (candidate.binding == binding)
                {
                    bindingInfo = &candidate;
                    break;
                }
            }
            if (!bindingInfo)
                throw std::runtime_error("Descriptor binding is not declared in the layout");
            if (bindingInfo->type != vk::DescriptorType::eCombinedImageSampler &&
                bindingInfo->type != vk::DescriptorType::eSampledImage)
            {
                throw std::runtime_error("Declared descriptor binding is not a texture binding");
            }
            if (arrayElement >= bindingInfo->descriptorCount)
                throw std::runtime_error("Descriptor array element is out of range");

            const vk::DescriptorImageInfo imageInfo(
                sampler->GetSampler(),
                **texture->GetImageView(),
                texture->GetLayout());

            for (vk::raii::DescriptorSet& descriptorSet : m_descriptorSets)
            {
                vk::WriteDescriptorSet descriptorWrite;
                descriptorWrite.dstSet = *descriptorSet;
                descriptorWrite.dstBinding = binding;
                descriptorWrite.dstArrayElement = arrayElement;
                descriptorWrite.descriptorType = bindingInfo->type;
                descriptorWrite.descriptorCount = 1;
                descriptorWrite.pImageInfo = &imageInfo;

                m_device->GetDevice()->updateDescriptorSets(descriptorWrite, {});
            }
        }

        vk::DescriptorSet UniformDescriptorSet::GetDescriptorSet(uint32_t frameIndex) const
        {
            if (frameIndex >= m_descriptorSets.size())
                throw std::out_of_range("Descriptor set frame index is out of range");

            return *m_descriptorSets[frameIndex];
        }
    }
}