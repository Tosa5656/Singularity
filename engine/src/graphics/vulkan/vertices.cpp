#include "singularity/graphics/vertices.h"

#include <stdexcept>
#include <utility>

namespace Singularity
{
    namespace Vulkan
    {
        namespace
        {
            Buffer::CreateInfo MakeVertexBufferCreateInfo(
                Allocator* allocator,
                Device* device,
                const std::vector<Vertex>& vertices)
            {
                if (vertices.empty())
                    throw std::runtime_error("Cannot create a vertex buffer without vertices");

                return Buffer::CreateInfo{
                    allocator,
                    device,
                    sizeof(Vertex) * vertices.size(),
                    vk::BufferUsageFlagBits::eVertexBuffer,
                    vertices.data()
                };
            }
        }

        VertexBuffer::VertexBuffer(Allocator* allocator, Device* device, std::vector<Vertex> vertices)
            : Buffer(MakeVertexBufferCreateInfo(allocator, device, vertices)),
              m_vertices(std::move(vertices)) {}
    }
}
