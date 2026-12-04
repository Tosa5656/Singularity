#include "singularity/scene/gameobject.h"

#include "singularity/components/component.h"
#include "singularity/components/transform.h"
#include "singularity/scene/scene.h"

namespace Singularity
{
    namespace Scene
    {
        GameObject::GameObject(const std::string& name)
            : m_name(name)
            , m_isActive(true)
            , m_awake(false)
            , m_started(false)
            , m_destroyed(false)
            , m_scene(nullptr)
            , m_transform(nullptr)
            , m_components()
        {
            AddComponent<Components::Transform>();
        }

        GameObject::~GameObject()
        {
            Destroy();
        }

        void GameObject::Awake()
        {
            if (m_awake || m_destroyed) return;

            m_awake = true;
            for (size_t index = 0; index < m_components.size(); ++index)
                m_components[index]->NotifyAwake();
        }

        void GameObject::Start()
        {
            if (m_destroyed) return;
            if (!m_awake) Awake();
            if (m_started) return;

            m_started = true;
            for (size_t index = 0; index < m_components.size(); ++index)
                m_components[index]->NotifyStart();
        }

        void GameObject::Update(float deltaTime)
        {
            if (!m_isActive || m_destroyed) return;

            for (size_t index = 0; index < m_components.size(); ++index)
            {
                Components::Component* component = m_components[index].get();
                if (component && component->IsActive())
                    component->Update(deltaTime);
            }
        }

        void GameObject::FixedUpdate()
        {
            if (!m_isActive || m_destroyed) return;

            for (size_t index = 0; index < m_components.size(); ++index)
            {
                Components::Component* component = m_components[index].get();
                if (component && component->IsActive())
                    component->FixedUpdate();
            }
        }

        void GameObject::SetName(const std::string& name)
        {
            m_name = name;
        }

        void GameObject::SetActive(bool active)
        {
            if (m_isActive == active || m_destroyed) return;

            m_isActive = active;

            for (auto& component : m_components)
                component->RefreshActivation();
        }

        void GameObject::SetScene(Scene* scene)
        {
            m_scene = scene;
        }

        void GameObject::Destroy()
        {
            if (m_destroyed) return;

            m_destroyed = true;
            m_isActive = false;

            for (auto& component : m_components)
                component->NotifyDestroy();
        }

        void GameObject::NotifyComponentRemoved(Components::Component* component)
        {
            if (m_scene)
                m_scene->NotifyComponentRemoved(component);
        }

        Components::Transform* GameObject::GetTransform() const
        {
            return m_transform;
        }

        bool GameObject::IsActive() const
        {
            return m_isActive && !m_destroyed;
        }

        bool GameObject::IsDestroyed() const
        {
            return m_destroyed;
        }

        Scene* GameObject::GetScene() const
        {
            return m_scene;
        }

        const std::string& GameObject::GetName() const
        {
            return m_name;
        }
    }
}