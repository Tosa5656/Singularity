#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include <singularity/graphics/vertices.h>
#include <singularitylib_export.h>

namespace Singularity
{
    inline constexpr uint32_t kTransparentQueue = 3000;

    struct SINGULARITY_EXPORT MeshData
    {
        const std::vector<Vertex>* vertices = nullptr;
        const std::vector<uint32_t>* indices = nullptr;
        glm::mat4 model = glm::mat4(1.0f);

        uint32_t meshId = 0;
        uint32_t materialId = 0;
        uint32_t renderQueue = 2000;
        uint64_t revision = 0;
        std::string texturePath;
        glm::vec4 color = glm::vec4(1.0f);
        glm::vec3 ambient = glm::vec3(1.0f);
        glm::vec3 specular = glm::vec3(0.5f);
        float shininess = 32.0f;
    };

    struct SINGULARITY_EXPORT DrawSortKey
    {
        bool transparent = false;
        uint32_t queue = 0;
        float distance = 0.0f;
        uint32_t materialId = 0;
        uint32_t meshId = 0;
    };

    inline bool operator<(const DrawSortKey& left, const DrawSortKey& right)
    {
        if (left.transparent != right.transparent) return !left.transparent;
        if (left.queue != right.queue) return left.queue < right.queue;
        if (left.transparent)
        {
            if (left.distance != right.distance) return left.distance > right.distance;
        }
        else if (left.materialId != right.materialId)
        {
            return left.materialId < right.materialId;
        }
        return left.meshId < right.meshId;
    }

    inline DrawSortKey MeshSortKey(const MeshData& mesh, const glm::vec3& cameraPosition)
    {
        DrawSortKey key;
        key.transparent = mesh.renderQueue >= kTransparentQueue;
        key.queue = mesh.renderQueue;
        key.materialId = mesh.materialId;
        key.meshId = mesh.meshId;

        if (key.transparent)
            key.distance = glm::distance(glm::vec3(mesh.model[3]), cameraPosition);

        return key;
    }
}