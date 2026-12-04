#pragma once

#include <cstdint>

#include <glm/glm.hpp>

#include <singularitylib_export.h>

namespace Singularity
{
    enum class LightType : uint32_t
    {
        Directional = 0,
        Point = 1,
        Spot = 2
    };

#ifndef SINGULARITY_MAX_LIGHTS
#define SINGULARITY_MAX_LIGHTS 8
#endif

    constexpr uint32_t kMaxLights = SINGULARITY_MAX_LIGHTS;

    struct SINGULARITY_EXPORT LightData
    {
        LightType type = LightType::Point;
        glm::vec4 position = glm::vec4(5.0f, 5.0f, 5.0f, 1.0f);
        glm::vec4 direction = glm::vec4(0.0f, -1.0f, 0.0f, 0.0f);
        glm::vec4 color = glm::vec4(1.0f);
        glm::vec4 ambient = glm::vec4(0.1f, 0.1f, 0.1f, 1.0f);
        glm::vec3 attenuation = glm::vec3(1.0f, 0.09f, 0.032f);
        float cosInnerCutoff = 0.91f;
        float cosOuterCutoff = 0.82f;
    };
}