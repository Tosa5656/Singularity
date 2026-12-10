#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <singularitylib_export.h>

#include "gameobject.h"

namespace Singularity
{
    namespace Serialization
    {
        class SceneSerializer;
    }

    namespace Components
    {
        class Camera;
        class Component;
    }

    namespace Scene
    {
        class SINGULARITY_EXPORT Scene
        {
        public:
            explicit Scene(const std::string& name = "Scene");
            Scene(const Scene&) = delete;
            Scene& operator=(const Scene&) = delete;

            ~Scene();

            GameObject* CreateGameObject(const std::string& name = "GameObject", GameObject* parent = nullptr);
            GameObject* CreateGameObject(ObjectId id, const std::string& name, GameObject* parent = nullptr);

            bool RemoveGameObject(GameObject* gameObject);

            void Awake();
            void Start();
            void Update(float deltaTime);
            void FixedUpdate(float fixedDeltaTime);

            void SetName(const std::string& name);
            [[nodiscard]] const std::string& GetName() const;

            void SetInterpolationAlpha(float alpha);
            [[nodiscard]] float GetInterpolationAlpha() const;

            void SetActiveCamera(Components::Camera* camera);
            [[nodiscard]] Components::Camera* GetActiveCamera() const;

            [[nodiscard]] GameObject* GetGameObject(uint32_t index) const;
            [[nodiscard]] GameObject* GetGameObject(const std::string& name) const;
            [[nodiscard]] GameObject* GetGameObjectById(ObjectId id) const;
            [[nodiscard]] const std::vector<std::unique_ptr<GameObject>>& GetGameObjects() const;
            [[nodiscard]] std::vector<GameObject*> GetRootGameObjects() const;
            [[nodiscard]] std::vector<GameObject*> GetHierarchyGameObjects() const;

            [[nodiscard]] uint32_t GetGameObjectCount() const;

            static bool IsAlive(const Scene* scene);
        private:
            friend class GameObject;
            friend class Serialization::SceneSerializer;

            void EnsureInitialized();
            void AdoptObjects(Scene& source);
            void CleanupDestroyedObjects();
            void NotifyComponentRemoved(Components::Component* component);

            std::string m_name;
            std::vector<std::unique_ptr<GameObject>> m_gameObjects;
            std::unordered_map<ObjectId, GameObject*> m_objectIndex;
            Components::Camera* m_activeCamera = nullptr;
            bool m_awake = false;
            bool m_started = false;
            bool m_destroying = false;
            uint32_t m_updateDepth = 0;
            float m_interpolationAlpha = 0.0f;
        };

        class SINGULARITY_EXPORT SceneManager
        {
        public:
            SceneManager();
            SceneManager(const SceneManager&) = delete;
            SceneManager& operator=(const SceneManager&) = delete;

            ~SceneManager();

            Scene* CreateScene(const std::string& name = "Scene");
            bool RemoveScene(Scene* scene);

            [[nodiscard]] Scene* GetScene(uint32_t index) const;
            [[nodiscard]] Scene* GetScene(const std::string& name) const;
            [[nodiscard]] uint32_t GetSceneCount() const;

            void SetActiveScene(Scene* scene);
            [[nodiscard]] Scene* GetActiveScene() const;

            void Update(float deltaTime);
            void FixedUpdate(float fixedDeltaTime);

            static bool IsAlive(const SceneManager* sceneManager);
        private:
            bool OwnsScene(const Scene* scene) const;

            std::vector<std::unique_ptr<Scene>> m_scenes;
            Scene* m_activeScene = nullptr;
        };
    }
}