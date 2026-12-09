#pragma once

#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <singularitylib_export.h>

#include <singularity/core/id.h>
#include <singularity/reflection/type_id.h>

namespace Singularity
{
    namespace Components
    {
        class Component;
        class Transform;
    }

    namespace Scene
    {
        class Scene;

        class SINGULARITY_EXPORT GameObject
        {
        public:
            GameObject(const std::string& name = "GameObject");
            GameObject(const GameObject&) = delete;
            ~GameObject();

            GameObject& operator=(const GameObject&) = delete;

            void Awake();
            void Start();
            void Update(float deltaTime);
            void FixedUpdate(float fixedDeltaTime);

            template<typename T, typename... Args>
            T* AddComponent(Args&&... args);

            Components::Component* AddComponent(std::unique_ptr<Components::Component> component);
            Components::Component* CreateComponent(Reflection::TypeId typeId);

            template<typename T>
            bool RemoveComponent();

            void SetName(const std::string& name);
            void SetActive(bool active);

            template<typename T>
            T* GetComponent() const;

            [[nodiscard]] const std::vector<std::unique_ptr<Components::Component>>& GetComponents() const;

            Components::Transform* GetTransform() const;
            bool IsActive() const;
            bool IsDestroyed() const;
            Scene* GetScene() const;

            [[nodiscard]] ObjectId GetId() const;

            const std::string& GetName() const;

            void Destroy();
            void NotifyComponentRemoved(Components::Component* component);
        private:
            friend class Scene;
            friend class Components::Component;

            class SINGULARITY_EXPORT CallbackScope
            {
            public:
                explicit CallbackScope(GameObject* gameObject);
                ~CallbackScope();
            private:
                Scene* m_scene;
            };

            void CleanupDestroyedComponents();

            void SetScene(Scene* scene);
            void SetId(ObjectId id);

            std::string m_name;
            ObjectId m_id = kInvalidObjectId;
            bool m_isActive = true;
            bool m_awake = false;
            bool m_started = false;
            bool m_destroyed = false;
            Scene* m_scene = nullptr;
            Components::Transform* m_transform = nullptr;
            std::vector<std::unique_ptr<Components::Component>> m_components;
        };
    }
}

#include "gameobject.inl"