#pragma once

#include <cstdint>
#include <string_view>

namespace Singularity
{
    namespace Reflection
    {
        using TypeId = uint64_t;

        inline constexpr TypeId kInvalidTypeId = 0;

        constexpr TypeId HashTypeName(std::string_view name)
        {
            uint64_t hash = 14695981039346656037ull;
            for (unsigned char character : name)
            {
                hash ^= character;
                hash *= 1099511628211ull;
            }
            return hash ? hash : 1;
        }
    }
}