#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include <glm/glm.hpp>

#include <singularity/graphics/light.h>
#include <singularitylib_export.h>

namespace Singularity
{
    struct SINGULARITY_EXPORT GPULight
    {
        alignas(16) glm::vec4 position;
        alignas(16) glm::vec4 direction;
        alignas(16) glm::vec4 color;
        alignas(16) glm::vec4 ambient;
        alignas(16) glm::vec4 attenuation;
        alignas(16) glm::vec4 cutoff;
    };

    struct SINGULARITY_EXPORT UniformBufferObject
    {
        alignas(16) glm::mat4 model;
        alignas(16) glm::mat4 view;
        alignas(16) glm::mat4 projection;
        alignas(16) glm::mat4 normalMatrix;
        alignas(16) glm::vec4 color;
        alignas(16) glm::vec4 viewPosition;
        alignas(16) glm::vec4 materialAmbient;
        alignas(16) glm::vec4 materialSpecular;
        alignas(16) GPULight lights[kMaxLights];
        alignas(16) uint32_t lightCount = 0;
        uint32_t useTexture = 0;
    };

    static_assert(sizeof(GPULight) == 96, "GPULight must match the shader layout");
    static_assert(offsetof(UniformBufferObject, lights) == 320,
                  "UniformBufferObject.lights offset must match the shader");
    static_assert(offsetof(UniformBufferObject, lightCount) == 320 + kMaxLights * sizeof(GPULight),
                  "UniformBufferObject.lightCount offset must match the shader");
    static_assert(offsetof(UniformBufferObject, useTexture) ==
                      offsetof(UniformBufferObject, lightCount) + sizeof(uint32_t),
                  "UniformBufferObject.useTexture offset must match the shader");
    static_assert(sizeof(UniformBufferObject) ==
                      ((offsetof(UniformBufferObject, useTexture) + sizeof(uint32_t) + 15u) / 16u) * 16u,
                  "UniformBufferObject size must match the shader");

    inline void FillLightData(UniformBufferObject& ubo, const std::vector<LightData>& lights)
    {
        const uint32_t lightCount = std::min<uint32_t>(
            static_cast<uint32_t>(lights.size()), kMaxLights);

        for (uint32_t index = 0; index < kMaxLights; ++index)
        {
            if (index < lightCount)
            {
                const LightData& light = lights[index];
                ubo.lights[index].position = light.position;
                ubo.lights[index].position.w =
                    static_cast<float>(static_cast<uint32_t>(light.type));
                ubo.lights[index].direction = light.direction;
                ubo.lights[index].color = light.color;
                ubo.lights[index].ambient = light.ambient;
                ubo.lights[index].attenuation = glm::vec4(light.attenuation, 0.0f);
                ubo.lights[index].cutoff = glm::vec4(
                    light.cosInnerCutoff, light.cosOuterCutoff, 0.0f, 0.0f);
            }
            else
            {
                std::memset(&ubo.lights[index], 0, sizeof(GPULight));
            }
        }

        ubo.lightCount = lightCount;
    }
}