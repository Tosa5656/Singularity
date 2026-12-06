#pragma once

#include <singularitylib_export.h>

namespace Singularity
{
    namespace Scene
    {
        class GameObject;
    }

    namespace Components
    {
        class SINGULARITY_EXPORT Component
        {
        public:
            virtual ~Component() = default;

            // Stops the component immediately; its Scene reclaims storage after
            // Update/FixedUpdate. The required Transform cannot be removed alone.
            void Destroy();

            virtual void Awake() {}
            virtual void Start() {}
            virtual void Update(float) {}
            virtual void FixedUpdate() {}
            virtual void OnEnable() {}
            virtual void OnDisable() {}
            virtual void OnDestroy() {}

            void SetEnabled(bool enabled);
            bool IsEnabled() const;

            bool IsActive() const;

            bool IsDestroyed() const;

            void SetGameObject(Scene::GameObject* gameObject);
            Scene::GameObject* GetGameObject() const;

            template<typename T>
            T* GetComponent() const;
        protected:
            Scene::GameObject* m_gameObject = nullptr;
            bool m_enabled = true;
        private:
            friend class Scene::GameObject;

            void RefreshActivation();
            void NotifyAwake();
            void NotifyStart();
            void NotifyDestroy();

            bool m_isActive = false;
            bool m_awake = false;
            bool m_started = false;
            bool m_activationNotified = false;
            bool m_destroyed = false;
        };
    }
}

#include "component.inl"
