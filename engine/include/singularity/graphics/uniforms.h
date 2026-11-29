#pragma once

#include <singularitylib_export.h>
#include <glm/glm.hpp>

namespace Singularity
{
    struct SINGULARITY_EXPORT UniformBufferObject
    {
        alignas(16) glm::mat4 model;
        alignas(16) glm::mat4 view;
        alignas(16) glm::mat4 projection;
    };
}