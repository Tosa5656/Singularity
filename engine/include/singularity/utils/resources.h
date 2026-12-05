#pragma once

#include <singularitylib_export.h>
#include <cstdint>
#include <string>
#include <vector>

#include "singularity/graphics/texture.h"
#include "singularity/graphics/vertices.h"

namespace Singularity
{
    namespace Utils
    {
        struct SINGULARITY_EXPORT ModelData
        {
            std::vector<Vertex> vertices;
            std::vector<uint32_t> indices;
        };

        class SINGULARITY_EXPORT ResourceManager
        {
        public:
            [[nodiscard]] static ModelData LoadModel(const std::string& filePath);
            [[nodiscard]] static TextureData LoadTexture(
                const std::string& filePath,
                int desiredChannels = 4,
                bool flipVertically = true);

        };
    }
}
