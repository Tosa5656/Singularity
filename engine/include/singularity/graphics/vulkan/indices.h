#pragma once

#ifndef SINGULARITY_ENABLE_VULKAN
#error "Vulkan not enabled in CMake!"
#endif

#include <vulkan/vulkan_raii.hpp>
#include <singularitylib_export.h>
#include "buffer.h"

#include <cstdint>
#include <vector>

namespace Singularity
{
    namespace Vulkan
    {
        class SINGULARITY_EXPORT IndexBuffer : public Buffer
        {
        public:
            IndexBuffer() noexcept = default;
            explicit IndexBuffer(Allocator* allocator, Device* device, std::vector<uint32_t> indices);
            ~IndexBuffer() override = default;

            IndexBuffer(const IndexBuffer&) = delete;
            IndexBuffer& operator=(const IndexBuffer&) = delete;
            IndexBuffer(IndexBuffer&&) noexcept = default;
            IndexBuffer& operator=(IndexBuffer&&) noexcept = default;

            [[nodiscard]] uint32_t GetIndicesCount() const noexcept
            {
                return static_cast<uint32_t>(m_indices.size());
            }
        private:
            std::vector<uint32_t> m_indices;
        };
    }
}