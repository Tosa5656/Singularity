#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <singularitylib_export.h>

#include "gameobject.h"

namespace Singularity
{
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

            GameObject* CreateGameObject(const std::string& name = "GameObject");
            // Marks the object immediately; storage is reclaimed after Update/FixedUpdate.
            bool RemoveGameObject(GameObject* gameObject);

            void Awake();
            void Start();
            void Update(float deltaTime);
            void FixedUpdate();

            void SetName(const std::string& name);
            const std::string& GetName() const;

            void SetActiveCamera(Components::Camera* camera);
            Components::Camera* GetActiveCamera() const;

            GameObject* GetGameObject(uint32_t index) const;
            GameObject* GetGameObject(const std::string& name) const;
            const std::vector<std::unique_ptr<GameObject>>& GetGameObjects() const;
            // Includes pending removals until the next Update/FixedUpdate completes.
            uint32_t GetGameObjectCount() const;

            static bool IsAlive(const Scene* scene);
        private:
            friend class GameObject;

            void EnsureInitialized();
            void CleanupDestroyedObjects();
            void NotifyComponentRemoved(Components::Component* component);

            std::string m_name;
            std::vector<std::unique_ptr<GameObject>> m_gameObjects;
            Components::Camera* m_activeCamera = nullptr;
            bool m_awake = false;
            bool m_started = false;
            uint32_t m_updateDepth = 0;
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

            Scene* GetScene(uint32_t index) const;
            Scene* GetScene(const std::string& name) const;
            uint32_t GetSceneCount() const;

            void SetActiveScene(Scene* scene);
            Scene* GetActiveScene() const;

            void Update(float deltaTime);

            static bool IsAlive(const SceneManager* sceneManager);
        private:
            bool OwnsScene(const Scene* scene) const;

            std::vector<std::unique_ptr<Scene>> m_scenes;
            Scene* m_activeScene = nullptr;
        };
    }
}
