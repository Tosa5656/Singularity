#pragma once

#include <cstdint>
#include <string_view>

#include <singularity/core/id.h>

namespace Singularity
{
    namespace Reflection
    {
        using TypeId = uint64_t;

        inline constexpr TypeId kInvalidTypeId = 0;

        constexpr TypeId HashTypeName(std::string_view name)
        {
            return Fnv1a64(name);
        }
    }
}
