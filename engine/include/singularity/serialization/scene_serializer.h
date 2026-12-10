#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include <singularitylib_export.h>

#include <singularity/core/result.h>

namespace Singularity
{
    namespace Scene
    {
        class Scene;
    }

    namespace Serialization
    {
        class SINGULARITY_EXPORT SceneSerializer
        {
        public:
            static constexpr std::uint32_t kFormatVersion = 2;

            [[nodiscard]] static Result<std::string> Serialize(const Scene::Scene& scene);
            [[nodiscard]] static Result<void> Deserialize(std::string_view document, Scene::Scene& scene);

            [[nodiscard]] static Result<void> SaveToFile(const Scene::Scene& scene, const std::string& filePath);
            [[nodiscard]] static Result<void> LoadFromFile(const std::string& filePath, Scene::Scene& scene);
        };
    }
}