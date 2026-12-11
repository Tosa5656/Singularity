#include "singularity/graphics/scene_render.h"
#include "singularity/utils/logger.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include <singularity/graphics/render.h>
#include <singularity/components/camera.h>
#include <singularity/components/light.h>
#include <singularity/components/material.h>
#include <singularity/components/mesh.h>
#include <singularity/components/meshrenderer.h>
#include <singularity/components/transform.h>
#include <singularity/scene/gameobject.h>
#include <singularity/scene/scene.h>

namespace Singularity
{
    void RenderPipeline::BeginFrameStatistics()
    {
        const auto now = std::chrono::steady_clock::now();
        if (m_statisticsHasPreviousFrame)
        {
            m_statistics.frameTimeMs = std::chrono::duration<float, std::milli>(
                now - m_statisticsPreviousFrameStart).count();
        }

        m_statisticsFrameStart = now;
        m_statisticsPreviousFrameStart = now;
        m_statisticsHasPreviousFrame = true;
    }

    void RenderPipeline::EndFrameStatistics()
    {
        m_statistics.renderTimeMs = std::chrono::duration<float, std::milli>(
            std::chrono::steady_clock::now() - m_statisticsFrameStart).count();
    }

    Scene::Scene* RenderPipeline::GetRenderScene() const
    {
        if (m_scene && Scene::Scene::IsAlive(m_scene))
            return m_scene;

        if (m_sceneManager && Scene::SceneManager::IsAlive(m_sceneManager))
        {
            Scene::Scene* activeScene = m_sceneManager->GetActiveScene();
            if (activeScene && Scene::Scene::IsAlive(activeScene))
                return activeScene;
        }

        return nullptr;
    }

    Components::Camera* RenderPipeline::GetRenderCamera() const
    {
        Scene::Scene* scene = GetRenderScene();
        if (!scene)
            return nullptr;

        if (m_camera &&
            Components::Component::IsAlive(m_camera) &&
            !m_camera->IsDestroyed() &&
            m_camera->IsActive())
        {
            Scene::GameObject* owner = m_camera->GetGameObject();
            if (owner && owner->GetScene() == scene)
                return m_camera;
        }

        return scene->GetActiveCamera();
    }

    namespace
    {
        Components::Camera* ResolveCamera(const Scene::Scene* scene,
                                          Components::Camera* cameraOverride)
        {
            if (!scene)
                return nullptr;

            if (cameraOverride &&
                (!Components::Component::IsAlive(cameraOverride) ||
                 cameraOverride->IsDestroyed() ||
                 !cameraOverride->IsActive()))
            {
                cameraOverride = nullptr;
            }

            if (!cameraOverride)
                return scene->GetActiveCamera();

            Scene::GameObject* owner = cameraOverride->GetGameObject();
            if (!owner || owner->GetScene() != scene)
                return scene->GetActiveCamera();

            return cameraOverride;
        }
    }

    SceneDrawData CollectSceneDrawData(const Scene::Scene* scene,
                                       float aspect,
                                       Components::Camera* cameraOverride)
    {
        SceneDrawData data;
        CollectSceneDrawData(scene, aspect, data, cameraOverride);
        return data;
    }

    void CollectSceneDrawData(const Scene::Scene* scene,
                              float aspect,
                              SceneDrawData& data,
                              Components::Camera* cameraOverride)
    {
        data.meshes.clear();
        data.lights.clear();
        data.view = glm::mat4(1.0f);
        data.projection = glm::mat4(1.0f);
        data.cameraPosition = glm::vec3(0.0f);
        data.hasCamera = false;

        if (!scene)
            return;

        if (Components::Camera* camera = ResolveCamera(scene, cameraOverride))
        {
            if (camera->IsActive())
            {
                const float safeAspect = (aspect > 0.0f && std::isfinite(aspect)) ? aspect : 1.0f;
                data.hasCamera = true;
                data.view = camera->GetViewMatrix();
                data.projection = camera->GetProjectionMatrix(safeAspect);
                data.cameraPosition = camera->GetPosition();
            }
        }

        bool warnedTooManyLights = false;
        for (const std::unique_ptr<Scene::GameObject>& gameObject : scene->GetGameObjects())
        {
            if (!gameObject || !gameObject->IsActive())
                continue;

            Components::Light* light = gameObject->GetComponent<Components::Light>();
            if (!light || !light->IsActive())
                continue;

            if (data.lights.size() >= kMaxLights)
            {
                warnedTooManyLights = true;
                break;
            }

            data.lights.push_back(light->GetLightData());
        }

        if (warnedTooManyLights)
        {
            static bool warned = false;
            if (!warned)
            {
                Utils::Logger::LogWarning("Scene", "Scene contains more than " + std::to_string(kMaxLights) +
                    " lights; extra lights are ignored");
                warned = true;
            }
        }

        for (const std::unique_ptr<Scene::GameObject>& gameObject : scene->GetGameObjects())
        {
            if (!gameObject || !gameObject->IsActive())
                continue;

            Components::MeshRenderer* meshRenderer = gameObject->GetComponent<Components::MeshRenderer>();
            if (!meshRenderer || !meshRenderer->IsActive() || !meshRenderer->IsRendering())
                continue;

            Components::Mesh* mesh = meshRenderer->GetMesh();
            if (!mesh || !mesh->IsActive())
                continue;

            const std::vector<Vertex>& vertices = mesh->GetVertices();
            const std::vector<uint32_t>& indices = mesh->GetIndices();
            if (vertices.empty() || indices.empty())
                continue;

            Components::Transform* transform = gameObject->GetTransform();
            if (!transform)
                continue;

            MeshData meshData;
            meshData.vertices = &vertices;
            meshData.indices = &indices;
            meshData.model = transform->GetWorldMatrix();
            meshData.meshId = mesh->GetId();
            meshData.revision = mesh->GetRevision();

            Components::Material* material = gameObject->GetComponent<Components::Material>();
            if (material && material->IsActive())
            {
                meshData.materialId = material->GetId();
                meshData.shader = material->GetShader();
                meshData.renderQueue = material->GetRenderQueue();
                meshData.texturePath = material->GetTexturePath();
                meshData.color = material->GetColor();
                meshData.ambient = material->GetAmbient();
                meshData.specular = material->GetSpecular();
                meshData.shininess = material->GetShininess();
            }

            data.meshes.push_back(std::move(meshData));
        }

        std::sort(data.meshes.begin(), data.meshes.end(),
                  [&data](const MeshData& left, const MeshData& right)
                  {
                      return MeshSortKey(left, data.cameraPosition) < MeshSortKey(right, data.cameraPosition);
                  });
    }
}