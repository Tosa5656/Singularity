#include "singularity/components/component.h"

#include <unordered_set>

#include <singularity/reflection/registration.h>
#include <singularity/scene/gameobject.h>
#include <singularity/components/transform.h>

namespace Singularity
{
    namespace Components
    {
        namespace
        {
            std::unordered_set<const Component*>& AliveComponents()
            {
                static auto* components = new std::unordered_set<const Component*>();
                return *components;
            }
        }

        Component::Component()
        {
            AliveComponents().insert(this);
        }

        Component::~Component()
        {
            AliveComponents().erase(this);
        }

        bool Component::IsAlive(const Component* component)
        {
            return component && AliveComponents().find(component) != AliveComponents().end();
        }

        SINGULARITY_REGISTER_ROOT_COMPONENT(Component, Reflection::TypeFlags::Abstract)
        {
            using namespace Reflection;

            SINGULARITY_PROPERTY(Component, m_enabled, "enabled", Bool,
                DisplayName("Enabled"),
                Tooltip("Component receives updates and takes part in rendering"));
        }

        void Component::Destroy()
        {
            Scene::GameObject::CallbackScope scope(m_gameObject);
            if (m_destroyed) return;

            if (m_gameObject && m_gameObject->GetTransform() == this)
                return;
            NotifyDestroy();

            if (m_gameObject)
                m_gameObject->NotifyComponentRemoved(this);
        }

        void Component::SetEnabled(bool enabled)
        {
            if (m_enabled == enabled || m_destroyed) return;

            m_enabled = enabled;
            RefreshActivation();
        }

        bool Component::IsEnabled() const
        {
            return m_enabled;
        }

        bool Component::IsActive() const
        {
            return m_isActive;
        }

        bool Component::IsDestroyed() const
        {
            return m_destroyed;
        }

        void Component::SetGameObject(Scene::GameObject* gameObject)
        {
            m_gameObject = gameObject;
            RefreshActivation();
        }

        Scene::GameObject* Component::GetGameObject() const
        {
            return m_gameObject;
        }

        void Component::RefreshActivation()
        {
            Scene::GameObject::CallbackScope scope(m_gameObject);
            const bool active = !m_destroyed && m_enabled && m_gameObject && m_gameObject->IsActive();
            m_isActive = active;

            if (!m_awake || m_destroyed)
                return;

            if (active && !m_activationNotified)
            {
                m_activationNotified = true;
                OnEnable();
            }
            else if (!active && m_activationNotified)
            {
                m_activationNotified = false;
                OnDisable();
            }
        }

        void Component::NotifyAwake()
        {
            Scene::GameObject::CallbackScope scope(m_gameObject);
            if (m_awake || m_destroyed) return;

            m_awake = true;
            Awake();
            RefreshActivation();
        }

        void Component::NotifyStart()
        {
            Scene::GameObject::CallbackScope scope(m_gameObject);
            if (m_started || m_destroyed) return;

            NotifyAwake();
            if (m_destroyed) return;
            m_started = true;
            Start();
        }

        void Component::NotifyDestroy()
        {
            Scene::GameObject::CallbackScope scope(m_gameObject);
            if (m_destroyed) return;

            m_destroyed = true;
            m_isActive = false;

            if (m_activationNotified)
            {
                m_activationNotified = false;
                OnDisable();
            }

            OnDestroy();
        }
    }
}
