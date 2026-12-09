#include "singularity/serialization/value.h"

#include <charconv>
#include <cstddef>
#include <string>
#include <system_error>

namespace Singularity
{
    namespace Serialization
    {
        namespace
        {
            bool IsNumberArray(const Json& value, std::size_t size)
            {
                if (!value.is_array() || value.size() != size)
                    return false;

                for (const Json& element : value)
                {
                    if (!element.is_number())
                        return false;
                }

                return true;
            }
        }

        Json EncodeVec3(const glm::vec3& value)
        {
            return Json::array({ value.x, value.y, value.z });
        }

        std::optional<glm::vec3> DecodeVec3(const Json& value)
        {
            if (!IsNumberArray(value, 3))
                return std::nullopt;

            return glm::vec3(
                value[0].get<float>(),
                value[1].get<float>(),
                value[2].get<float>());
        }

        Json EncodeVec4(const glm::vec4& value)
        {
            return Json::array({ value.x, value.y, value.z, value.w });
        }

        std::optional<glm::vec4> DecodeVec4(const Json& value)
        {
            if (!IsNumberArray(value, 4))
                return std::nullopt;

            return glm::vec4(
                value[0].get<float>(),
                value[1].get<float>(),
                value[2].get<float>(),
                value[3].get<float>());
        }

        Json EncodeQuat(const glm::quat& value)
        {
            return Json::array({ value.x, value.y, value.z, value.w });
        }

        std::optional<glm::quat> DecodeQuat(const Json& value)
        {
            if (!IsNumberArray(value, 4))
                return std::nullopt;

            return glm::quat(
                value[3].get<float>(),
                value[0].get<float>(),
                value[1].get<float>(),
                value[2].get<float>());
        }

        Json EncodeUInt64(std::uint64_t value)
        {
            return std::to_string(value);
        }

        std::optional<std::uint64_t> DecodeUInt64(const Json& value)
        {
            if (!value.is_string())
                return std::nullopt;

            const std::string& text = value.get_ref<const std::string&>();
            std::uint64_t result = 0;
            const auto parsed = std::from_chars(text.data(), text.data() + text.size(), result);
            if (parsed.ec != std::errc() || parsed.ptr != text.data() + text.size())
                return std::nullopt;

            return result;
        }

        Json EncodeAssetId(AssetId assetId)
        {
            return EncodeUInt64(assetId);
        }

        std::optional<AssetId> DecodeAssetId(const Json& value)
        {
            const std::optional<std::uint64_t> assetId = DecodeUInt64(value);
            if (!assetId)
                return std::nullopt;

            return static_cast<AssetId>(*assetId);
        }
    }
}