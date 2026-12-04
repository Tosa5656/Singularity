#pragma once

#include <vector>

#include <glm/glm.hpp>

#include <singularity/graphics/light.h>
#include <singularity/graphics/mesh_data.h>
#include <singularitylib_export.h>

namespace Singularity
{
    namespace Scene
    {
        class Scene;
    }

    struct SINGULARITY_EXPORT SceneDrawData
    {
        std::vector<MeshData> meshes;
        std::vector<LightData> lights;
        glm::mat4 view = glm::mat4(1.0f);
        glm::mat4 projection = glm::mat4(1.0f);
        glm::vec3 cameraPosition = glm::vec3(0.0f);
        bool hasCamera = false;
    };

    SINGULARITY_EXPORT SceneDrawData CollectSceneDrawData(const Scene::Scene* scene, float aspect);

    SINGULARITY_EXPORT void CollectSceneDrawData(const Scene::Scene* scene,
                                                 float aspect,
                                                 SceneDrawData& data);
}