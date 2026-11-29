#include "singularity/graphics/vulkan/indices.h"

#include <stdexcept>
#include <utility>

namespace Singularity
{
    namespace Vulkan
    {
        namespace
        {
            Buffer::CreateInfo MakeIndexBufferCreateInfo(
                Allocator* allocator,
                Device* device,
                const std::vector<uint32_t>& indices)
            {
                if (indices.empty())
                    throw std::runtime_error("Cannot create an index buffer without indices");

                return Buffer::CreateInfo{
                    allocator,
                    device,
                    static_cast<vk::DeviceSize>(sizeof(uint32_t) * indices.size()),
                    vk::BufferUsageFlagBits::eIndexBuffer,
                    indices.data()
                };
            }
        }

        IndexBuffer::IndexBuffer(Allocator* allocator, Device* device, std::vector<uint32_t> indices)
            : Buffer(MakeIndexBufferCreateInfo(allocator, device, indices)),
              m_indices(std::move(indices)) {}
    }
}