#pragma once

#include <cstdint>

#include <singularitylib_export.h>

namespace Singularity
{
    namespace Utils
    {
        class ShaderPackReader;

        enum class ShaderAPI : uint16_t
        {
            Unknown = 0,
            OpenGL = 1,
            Vulkan = 2,
            DirectX11 = 3,
            DirectX12 = 4,
            Metal = 5
        };

        enum class ShaderStage : uint16_t
        {
            Unknown = 0,
            Vertex = 1,
            Fragment = 2,
            Compute = 3,
            Geometry = 4
        };

        enum class ShaderSourceFormat : uint8_t
        {
            Text = 0,
            Binary = 1
        };

        struct SINGULARITY_EXPORT ShaderReference
        {
            const ShaderPackReader* pack = nullptr;
            uint32_t variantHash = 0;

            [[nodiscard]] bool IsValid() const noexcept
            {
                return pack != nullptr;
            }

            [[nodiscard]] uint64_t GetSortKey() const noexcept
            {
                if (!pack)
                    return 0;

                const uint64_t packKey = static_cast<uint64_t>(reinterpret_cast<std::uintptr_t>(pack));
                return (packKey * 1099511628211ull) ^ static_cast<uint64_t>(variantHash);
            }
        };
    }
}
