#include "singularity/graphics/vertices.h"

#include <cstring>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace Singularity
{
    namespace Vulkan
    {
        VertexBuffer::VertexBuffer() = default;

        VertexBuffer::VertexBuffer(const Device* device,
                                   const PhysicalDevice* physicalDevice,
                                   std::vector<Vertex> vertices)
            : m_vertices(std::move(vertices))
        {
            if (!device || !device->GetDevice())
                throw std::runtime_error("Cannot create a vertex buffer without a logical device");
            if (!physicalDevice || !physicalDevice->GetDevice())
                throw std::runtime_error("Cannot create a vertex buffer without a physical device");
            if (m_vertices.empty())
                throw std::runtime_error("Cannot create a vertex buffer without vertices");

            const vk::DeviceSize bufferSize = sizeof(Vertex) * m_vertices.size();

            vk::BufferCreateInfo bufferInfo;
            bufferInfo.size = bufferSize;
            bufferInfo.usage = vk::BufferUsageFlagBits::eVertexBuffer;
            bufferInfo.sharingMode = vk::SharingMode::eExclusive;
            m_vertexBuffer = vk::raii::Buffer(*device->GetDevice(), bufferInfo);

            const vk::MemoryRequirements memoryRequirements = m_vertexBuffer.getMemoryRequirements();
            vk::MemoryAllocateInfo allocateInfo;
            allocateInfo.allocationSize = memoryRequirements.size;
            allocateInfo.memoryTypeIndex = FindMemoryType(
                *physicalDevice->GetDevice(),
                memoryRequirements.memoryTypeBits,
                vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
            m_vertexBufferMemory = vk::raii::DeviceMemory(*device->GetDevice(), allocateInfo);

            m_vertexBuffer.bindMemory(*m_vertexBufferMemory, 0);

            void* data = m_vertexBufferMemory.mapMemory(0, bufferSize);
            std::memcpy(data, m_vertices.data(), static_cast<size_t>(bufferSize));
            m_vertexBufferMemory.unmapMemory();

#ifndef NDEBUG
            std::cout << "Created Vulkan vertex buffer with " << m_vertices.size() << " vertices" << std::endl;
#endif
        }

        uint32_t VertexBuffer::FindMemoryType(const vk::raii::PhysicalDevice& physicalDevice,
                                              uint32_t typeFilter,
                                              vk::MemoryPropertyFlags properties)
        {
            const vk::PhysicalDeviceMemoryProperties memoryProperties = physicalDevice.getMemoryProperties();
            for (uint32_t i = 0; i < memoryProperties.memoryTypeCount; ++i)
            {
                if ((typeFilter & (1u << i)) != 0 &&
                    (memoryProperties.memoryTypes[i].propertyFlags & properties) == properties)
                    return i;
            }

            throw std::runtime_error("Failed to find suitable Vulkan memory type");
        }
    }
}
