#pragma once

#include "singularity/singularity_info.h"
#include <singularitylib_export.h>
#include <glm/glm.hpp>
#include <array>
#include <cstddef>
#include <vector>

#ifdef SINGULARITY_ENABLE_VULKAN
#include <vulkan/vulkan_raii.hpp>
#include "vulkan/devices.h"
#endif

namespace Singularity
{
    struct SINGULARITY_EXPORT Vertex
    {
        glm::vec2 position;
        glm::vec3 color;

#ifdef SINGULARITY_ENABLE_VULKAN
        static vk::VertexInputBindingDescription GetBindingDescription()
        {
            vk::VertexInputBindingDescription vertexInputBindingDescription;
            vertexInputBindingDescription.binding = 0;
            vertexInputBindingDescription.stride = sizeof(Vertex);
            vertexInputBindingDescription.inputRate = vk::VertexInputRate::eVertex;

            return vertexInputBindingDescription;
        }

        static std::array<vk::VertexInputAttributeDescription, 2> GetAttributeDescriptions()
        {
            vk::VertexInputAttributeDescription vertexInputAttributeDescription;
            vertexInputAttributeDescription.location = 0;
            vertexInputAttributeDescription.binding = 0;
            vertexInputAttributeDescription.format = vk::Format::eR32G32Sfloat;
            vertexInputAttributeDescription.offset = offsetof(Vertex, position);

            vk::VertexInputAttributeDescription vertexInputAttrAttributeDescription;
            vertexInputAttrAttributeDescription.location = 1;
            vertexInputAttrAttributeDescription.binding = 0;
            vertexInputAttrAttributeDescription.format = vk::Format::eR32G32B32Sfloat;
            vertexInputAttrAttributeDescription.offset = offsetof(Vertex, color);

            return {vertexInputAttributeDescription, vertexInputAttrAttributeDescription};
        }
#endif
    };

#ifdef SINGULARITY_ENABLE_VULKAN
    namespace Vulkan
    {
        class SINGULARITY_EXPORT VertexBuffer
        {
        public:
            VertexBuffer();
            explicit VertexBuffer(const Device* device,
                                  const PhysicalDevice* physicalDevice,
                                  std::vector<Vertex> vertices);
            ~VertexBuffer() = default;

            VertexBuffer(const VertexBuffer&) = delete;
            VertexBuffer& operator=(const VertexBuffer&) = delete;
            VertexBuffer(VertexBuffer&&) noexcept = default;
            VertexBuffer& operator=(VertexBuffer&&) noexcept = default;

            vk::raii::Buffer* GetBuffer() { return &m_vertexBuffer; }
            const vk::raii::Buffer* GetBuffer() const { return &m_vertexBuffer; }
            uint32_t GetVertexCount() const { return static_cast<uint32_t>(m_vertices.size()); }
        private:
            static uint32_t FindMemoryType(const vk::raii::PhysicalDevice& physicalDevice,
                                           uint32_t typeFilter,
                                           vk::MemoryPropertyFlags properties);

            vk::raii::Buffer m_vertexBuffer = nullptr;
            vk::raii::DeviceMemory m_vertexBufferMemory = nullptr;
            std::vector<Vertex> m_vertices;
        };
    }
#endif
}