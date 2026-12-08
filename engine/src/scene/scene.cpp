#include "singularity/scene/scene.h"

#include <algorithm>
#include <unordered_set>

#include "singularity/components/camera.h"
#include "singularity/components/component.h"
#include "singularity/utils/logger.h"

namespace Singularity
{
    namespace Scene
    {
        namespace
        {
            class UpdateScope
            {
            public:
                explicit UpdateScope(uint32_t& depth) : m_depth(depth) { ++m_depth; }
                ~UpdateScope() { --m_depth; }
            private:
                uint32_t& m_depth;
            };

            std::unordered_set<const Scene*>& AliveScenes()
            {
                static std::unordered_set<const Scene*> scenes;
                return scenes;
            }

            std::unordered_set<const SceneManager*>& AliveSceneManagers()
            {
                static std::unordered_set<const SceneManager*> sceneManagers;
                return sceneManagers;
            }
        }

        Scene::Scene(const std::string& name)
            : m_name(name)
            , m_gameObjects()
            , m_activeCamera(nullptr)
            , m_awake(false)
            , m_started(false)
        {
            AliveScenes().insert(this);
        }

        Scene::~Scene()
        {
            AliveScenes().erase(this);
            m_activeCamera = nullptr;
            m_gameObjects.clear();
        }

        GameObject* Scene::CreateGameObject(const std::string& name)
        {
            UpdateScope scope(m_updateDepth);
            auto gameObject = std::make_unique<GameObject>(name);
            GameObject* raw = gameObject.get();
            raw->SetScene(this);
            m_objectIndex.emplace(raw->GetId(), raw);
            m_gameObjects.push_back(std::move(gameObject));

            if (m_awake)
                raw->Awake();
            if (m_started)
                raw->Start();

            return raw;
        }

        GameObject* Scene::CreateGameObject(ObjectId id, const std::string& name)
        {
            if (id == kInvalidObjectId)
                return CreateGameObject(name);

            auto existing = m_objectIndex.find(id);
            if (existing != m_objectIndex.end())
            {
                if (existing->second && !existing->second->IsDestroyed())
                {
                    Utils::Logger::LogError("Scene",
                        "Duplicate GameObject id " + std::to_string(id) + " while creating '" + name + "'",
                        Utils::LoggerErrorType::NonCritical);
                    return CreateGameObject(name);
                }

                m_objectIndex.erase(existing);
            }

            ReserveObjectId(id);

            UpdateScope scope(m_updateDepth);
            auto gameObject = std::make_unique<GameObject>(name);
            GameObject* raw = gameObject.get();
            raw->SetId(id);
            raw->SetScene(this);
            m_objectIndex.emplace(id, raw);
            m_gameObjects.push_back(std::move(gameObject));

            if (m_awake)
                raw->Awake();
            if (m_started)
                raw->Start();

            return raw;
        }

        bool Scene::RemoveGameObject(GameObject* gameObject)
        {
            UpdateScope scope(m_updateDepth);
            for (auto it = m_gameObjects.begin(); it != m_gameObjects.end(); ++it)
            {
                if (it->get() != gameObject) continue;

                if (m_activeCamera && m_activeCamera->GetGameObject() == gameObject)
                    m_activeCamera = nullptr;

                gameObject->Destroy();
                return true;
            }

            return false;
        }

        void Scene::Awake()
        {
            UpdateScope scope(m_updateDepth);
            if (m_awake) return;

            m_awake = true;
            for (size_t index = 0; index < m_gameObjects.size(); ++index)
            {
                if (m_gameObjects[index])
                    m_gameObjects[index]->Awake();
            }
        }

        void Scene::Start()
        {
            UpdateScope scope(m_updateDepth);
            if (m_started) return;
            if (!m_awake) Awake();

            m_started = true;
            for (size_t index = 0; index < m_gameObjects.size(); ++index)
            {
                if (m_gameObjects[index])
                    m_gameObjects[index]->Start();
            }
        }

        void Scene::Update(float deltaTime)
        {
            {
                UpdateScope scope(m_updateDepth);
                EnsureInitialized();

                for (size_t index = 0; index < m_gameObjects.size(); ++index)
                {
                    GameObject* gameObject = m_gameObjects[index].get();
                    if (gameObject && gameObject->IsActive())
                        gameObject->Update(deltaTime);
                }
            }
            if (m_updateDepth == 0)
                CleanupDestroyedObjects();
        }

        void Scene::FixedUpdate(float fixedDeltaTime)
        {
            {
                UpdateScope scope(m_updateDepth);
                EnsureInitialized();

                for (size_t index = 0; index < m_gameObjects.size(); ++index)
                {
                    GameObject* gameObject = m_gameObjects[index].get();
                    if (gameObject && gameObject->IsActive())
                        gameObject->FixedUpdate(fixedDeltaTime);
                }
            }
            if (m_updateDepth == 0)
                CleanupDestroyedObjects();
        }

        void Scene::CleanupDestroyedObjects()
        {
            UpdateScope scope(m_updateDepth);
            for (size_t index = 0; index < m_gameObjects.size(); ++index)
            {
                if (!m_gameObjects[index]->IsDestroyed())
                    m_gameObjects[index]->CleanupDestroyedComponents();
            }

            std::vector<std::unique_ptr<GameObject>> removed;
            for (size_t index = 0; index < m_gameObjects.size(); ++index)
            {
                if (m_gameObjects[index]->IsDestroyed())
                {
                    m_objectIndex.erase(m_gameObjects[index]->GetId());
                    removed.push_back(std::move(m_gameObjects[index]));
                }
            }
            std::erase_if(m_gameObjects, [](const auto& object) { return !object; });
        }

        void Scene::EnsureInitialized()
        {
            if (!m_awake)
                Awake();
            if (!m_started)
                Start();
        }

        void Scene::SetName(const std::string& name)
        {
            m_name = name;
        }

        const std::string& Scene::GetName() const
        {
            return m_name;
        }

        void Scene::SetInterpolationAlpha(float alpha)
        {
            m_interpolationAlpha = alpha;
        }

        float Scene::GetInterpolationAlpha() const
        {
            return m_interpolationAlpha;
        }

        void Scene::SetActiveCamera(Components::Camera* camera)
        {
            if (!camera)
            {
                m_activeCamera = nullptr;
                return;
            }

            Components::Component* component = camera;
            if (component->IsDestroyed() || !component->GetGameObject() || component->GetGameObject()->GetScene() != this)
                return;

            m_activeCamera = camera;
        }

        Components::Camera* Scene::GetActiveCamera() const
        {
            if (!m_activeCamera)
                return nullptr;

            Components::Component* component = m_activeCamera;
            if (component->IsDestroyed() || !component->GetGameObject() || component->GetGameObject()->GetScene() != this)
                return nullptr;

            return m_activeCamera;
        }

        void Scene::NotifyComponentRemoved(Components::Component* component)
        {
            if (m_activeCamera && component == m_activeCamera)
                m_activeCamera = nullptr;
        }

        GameObject* Scene::GetGameObject(uint32_t index) const
        {
            if (index >= m_gameObjects.size()) return nullptr;
            return m_gameObjects[index]->IsDestroyed() ? nullptr : m_gameObjects[index].get();
        }

        GameObject* Scene::GetGameObject(const std::string& name) const
        {
            for (const auto& gameObject : m_gameObjects)
            {
                if (!gameObject->IsDestroyed() && gameObject->GetName() == name)
                {
                    return gameObject.get();
                }
            }

            return nullptr;
        }

        GameObject* Scene::GetGameObjectById(ObjectId id) const
        {
            if (id == kInvalidObjectId)
                return nullptr;

            auto it = m_objectIndex.find(id);
            if (it == m_objectIndex.end() || !it->second || it->second->IsDestroyed())
                return nullptr;

            return it->second;
        }

        const std::vector<std::unique_ptr<GameObject>>& Scene::GetGameObjects() const
        {
            return m_gameObjects;
        }

        uint32_t Scene::GetGameObjectCount() const
        {
            return static_cast<uint32_t>(m_gameObjects.size());
        }

        bool Scene::IsAlive(const Scene* scene)
        {
            return scene && AliveScenes().find(scene) != AliveScenes().end();
        }

        SceneManager::SceneManager()
            : m_scenes()
            , m_activeScene(nullptr)
        {
            AliveSceneManagers().insert(this);
            m_activeScene = CreateScene("Scene");
        }

        SceneManager::~SceneManager()
        {
            AliveSceneManagers().erase(this);
            m_activeScene = nullptr;
            m_scenes.clear();
        }

        Scene* SceneManager::CreateScene(const std::string& name)
        {
            auto scene = std::make_unique<Scene>(name);
            Scene* raw = scene.get();
            m_scenes.push_back(std::move(scene));
            return raw;
        }

        bool SceneManager::RemoveScene(Scene* scene)
        {
            for (auto it = m_scenes.begin(); it != m_scenes.end(); ++it)
            {
                if (it->get() != scene) continue;

                if (m_activeScene == scene)
                    m_activeScene = nullptr;

                m_scenes.erase(it);
                return true;
            }

            return false;
        }

        Scene* SceneManager::GetScene(uint32_t index) const
        {
            if (index >= m_scenes.size()) return nullptr;
            return m_scenes[index].get();
        }

        Scene* SceneManager::GetScene(const std::string& name) const
        {
            for (const auto& scene : m_scenes)
            {
                if (scene->GetName() == name)
                {
                    return scene.get();
                }
            }

            return nullptr;
        }

        uint32_t SceneManager::GetSceneCount() const
        {
            return static_cast<uint32_t>(m_scenes.size());
        }

        void SceneManager::SetActiveScene(Scene* scene)
        {
            if (scene && !OwnsScene(scene))
                return;

            m_activeScene = scene;
        }

        Scene* SceneManager::GetActiveScene() const
        {
            if (!m_activeScene || !OwnsScene(m_activeScene) || !Scene::IsAlive(m_activeScene))
                return nullptr;

            return m_activeScene;
        }

        bool SceneManager::OwnsScene(const Scene* scene) const
        {
            return std::any_of(m_scenes.begin(), m_scenes.end(),
                               [scene](const std::unique_ptr<Scene>& candidate)
                               {
                                   return candidate.get() == scene;
                               });
        }

        void SceneManager::Update(float deltaTime)
        {
            if (Scene* activeScene = GetActiveScene())
                activeScene->Update(deltaTime);
        }

        void SceneManager::FixedUpdate(float fixedDeltaTime)
        {
            if (Scene* active = GetActiveScene())
                active->FixedUpdate(fixedDeltaTime);
        }

        bool SceneManager::IsAlive(const SceneManager* sceneManager)
        {
            return sceneManager &&
                   AliveSceneManagers().find(sceneManager) != AliveSceneManagers().end();
        }
    }
}
