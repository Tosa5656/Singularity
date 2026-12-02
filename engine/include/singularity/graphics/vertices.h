#pragma once

#include "singularity/singularity_info.h"
#include <singularitylib_export.h>
#include <glm/glm.hpp>
#include <array>
#include <cstddef>
#include <vector>

#ifdef SINGULARITY_ENABLE_VULKAN
#include <vulkan/vulkan_raii.hpp>
#include "vulkan/buffer.h"
#endif

#ifdef SINGULARITY_ENABLE_OPENGL
#include "opengl/buffer.h"
#endif

namespace Singularity
{
    struct SINGULARITY_EXPORT Vertex
    {
        glm::vec3 position;
        glm::vec3 color;
        glm::vec2 uv;
        glm::vec3 normal;

#ifdef SINGULARITY_ENABLE_VULKAN
        static vk::VertexInputBindingDescription GetBindingDescription()
        {
            vk::VertexInputBindingDescription vertexInputBindingDescription;
            vertexInputBindingDescription.binding = 0;
            vertexInputBindingDescription.stride = sizeof(Vertex);
            vertexInputBindingDescription.inputRate = vk::VertexInputRate::eVertex;

            return vertexInputBindingDescription;
        }

        static std::array<vk::VertexInputAttributeDescription, 4> GetAttributeDescriptions()
        {
            vk::VertexInputAttributeDescription vertexInputAttributeDescription;
            vertexInputAttributeDescription.location = 0;
            vertexInputAttributeDescription.binding = 0;
            vertexInputAttributeDescription.format = vk::Format::eR32G32B32Sfloat;
            vertexInputAttributeDescription.offset = offsetof(Vertex, position);

            vk::VertexInputAttributeDescription vertexInputAttrAttributeDescription;
            vertexInputAttrAttributeDescription.location = 1;
            vertexInputAttrAttributeDescription.binding = 0;
            vertexInputAttrAttributeDescription.format = vk::Format::eR32G32B32Sfloat;
            vertexInputAttrAttributeDescription.offset = offsetof(Vertex, color);

            vk::VertexInputAttributeDescription uvAttributeDescription;
            uvAttributeDescription.location = 2;
            uvAttributeDescription.binding = 0;
            uvAttributeDescription.format = vk::Format::eR32G32Sfloat;
            uvAttributeDescription.offset = offsetof(Vertex, uv);

            vk::VertexInputAttributeDescription normalInputAttrAttributeDescription;
            normalInputAttrAttributeDescription.location = 3;
            normalInputAttrAttributeDescription.binding = 0;
            normalInputAttrAttributeDescription.format = vk::Format::eR32G32B32Sfloat;
            normalInputAttrAttributeDescription.offset = offsetof(Vertex, normal);

            return {
                vertexInputAttributeDescription,
                vertexInputAttrAttributeDescription,
                uvAttributeDescription,
                normalInputAttrAttributeDescription
            };
        }
#endif
    };

#ifdef SINGULARITY_ENABLE_VULKAN
    namespace Vulkan
    {
        class SINGULARITY_EXPORT VertexBuffer : public Buffer
        {
        public:
            VertexBuffer() noexcept = default;
            VertexBuffer(Allocator* allocator, Device* device, std::vector<Vertex> vertices);
            ~VertexBuffer() override = default;

            VertexBuffer(const VertexBuffer&) = delete;
            VertexBuffer& operator=(const VertexBuffer&) = delete;
            VertexBuffer(VertexBuffer&&) noexcept = default;
            VertexBuffer& operator=(VertexBuffer&&) noexcept = default;

            [[nodiscard]] uint32_t GetVertexCount() const noexcept
            {
                return static_cast<uint32_t>(m_vertices.size());
            }
        private:
            std::vector<Vertex> m_vertices;
        };
    }
#endif

#ifdef SINGULARITY_ENABLE_OPENGL
    namespace OpenGL
    {
        class SINGULARITY_EXPORT VertexBuffer : public Buffer
        {
        public:
            VertexBuffer() noexcept = default;
            explicit VertexBuffer(std::vector<Vertex> vertices);
            ~VertexBuffer() override;

            VertexBuffer(const VertexBuffer&) = delete;
            VertexBuffer& operator=(const VertexBuffer&) = delete;
            VertexBuffer(VertexBuffer&& other) noexcept;
            VertexBuffer& operator=(VertexBuffer&& other) noexcept;

            void BindVertexArray() const noexcept;
            static void UnbindVertexArray() noexcept;

            [[nodiscard]] GLsizei GetVertexCount() const noexcept { return m_vertexCount; }
        private:
            void ReleaseVertexArray() noexcept;

            GLuint m_VAO = 0;
            GLsizei m_vertexCount = 0;
            std::vector<Vertex> m_vertices;
        };
    }
#endif
}