#include "singularity/components/component.h"

#include <singularity/scene/gameobject.h>

namespace Singularity
{
    namespace Components
    {
        void Component::SetEnabled(bool enabled)
        {
            if (m_enabled == enabled) return;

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
            const bool active = m_enabled && m_gameObject && m_gameObject->IsActive();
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
            if (m_awake || m_destroyed) return;

            m_awake = true;
            Awake();
            RefreshActivation();
        }

        void Component::NotifyStart()
        {
            if (m_started || m_destroyed) return;

            NotifyAwake();
            m_started = true;
            Start();
        }

        void Component::NotifyDestroy()
        {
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