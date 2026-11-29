#include "singularity/graphics/vertices.h"

#include <stdexcept>
#include <utility>

namespace Singularity
{
    namespace Vulkan
    {
        namespace
        {
            Buffer::CreateInfo MakeInvertedVertexBufferCreateInfo(
                Allocator* allocator,
                Device* device,
                std::vector<Vertex>& vertices)
            {
                if (vertices.empty())
                    throw std::runtime_error("Cannot create a vertex buffer without vertices");

                for (Vertex& vertex : vertices)
                    vertex.position.y = -vertex.position.y;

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
            : Buffer(MakeInvertedVertexBufferCreateInfo(allocator, device, vertices)),
              m_vertices(std::move(vertices)) {}
    }
}
