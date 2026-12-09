#pragma once

#include <cstdint>
#include <optional>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <singularitylib_export.h>

#include <singularity/core/id.h>

#include "json.h"

namespace Singularity
{
    namespace Serialization
    {
        [[nodiscard]] SINGULARITY_EXPORT Json EncodeVec3(const glm::vec3& value);
        [[nodiscard]] SINGULARITY_EXPORT std::optional<glm::vec3> DecodeVec3(const Json& value);

        [[nodiscard]] SINGULARITY_EXPORT Json EncodeVec4(const glm::vec4& value);
        [[nodiscard]] SINGULARITY_EXPORT std::optional<glm::vec4> DecodeVec4(const Json& value);

        [[nodiscard]] SINGULARITY_EXPORT Json EncodeQuat(const glm::quat& value);
        [[nodiscard]] SINGULARITY_EXPORT std::optional<glm::quat> DecodeQuat(const Json& value);

        [[nodiscard]] SINGULARITY_EXPORT Json EncodeUInt64(std::uint64_t value);
        [[nodiscard]] SINGULARITY_EXPORT std::optional<std::uint64_t> DecodeUInt64(const Json& value);

        [[nodiscard]] SINGULARITY_EXPORT Json EncodeAssetId(AssetId assetId);
        [[nodiscard]] SINGULARITY_EXPORT std::optional<AssetId> DecodeAssetId(const Json& value);
    }
}