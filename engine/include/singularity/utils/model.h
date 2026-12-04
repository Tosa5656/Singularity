#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <singularity/graphics/vertices.h>
#include <singularitylib_export.h>

namespace Singularity
{
    struct SINGULARITY_EXPORT ModelData
    {
        std::vector<Vertex> vertices;
        std::vector<uint32_t> indices;
    };

    namespace Utils
    {
        class SINGULARITY_EXPORT ModelLoader
        {
        public:
            static ModelData Load(const std::string& filePath);
        };
    }
}