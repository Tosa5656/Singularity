#pragma once

#include <cstdint>
#include <string_view>

#include <singularitylib_export.h>

namespace Singularity
{
    using ObjectId = uint64_t;
    using AssetId = uint64_t;

    inline constexpr ObjectId kInvalidObjectId = 0;
    inline constexpr AssetId kInvalidAssetId = 0;

    constexpr uint64_t Fnv1a64(std::string_view text)
    {
        uint64_t hash = 14695981039346656037ull;
        for (unsigned char character : text)
        {
            hash ^= character;
            hash *= 1099511628211ull;
        }
        return hash ? hash : 1;
    }

    constexpr AssetId HashAssetPath(std::string_view path)
    {
        if (path.empty())
            return kInvalidAssetId;

        uint64_t hash = 14695981039346656037ull;
        for (char character : path)
        {
            unsigned char normalized = character == '\\'
                ? static_cast<unsigned char>('/')
                : static_cast<unsigned char>(character);
            hash ^= normalized;
            hash *= 1099511628211ull;
        }
        return hash ? hash : 1;
    }

    SINGULARITY_EXPORT ObjectId GenerateObjectId();
    SINGULARITY_EXPORT void ReserveObjectId(ObjectId id);
}