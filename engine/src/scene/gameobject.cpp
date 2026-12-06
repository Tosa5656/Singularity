#include "singularity/scene/gameobject.h"

#include <algorithm>

#include "singularity/components/component.h"
#include "singularity/components/transform.h"
#include "singularity/scene/scene.h"

namespace Singularity
{
    namespace Scene
    {
        GameObject::CallbackScope::CallbackScope(GameObject* gameObject)
            : m_scene(gameObject ? gameObject->m_scene : nullptr)
        {
            if (m_scene) ++m_scene->m_updateDepth;
        }

        GameObject::CallbackScope::~CallbackScope()
        {
            if (m_scene) --m_scene->m_updateDepth;
        }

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
            CallbackScope scope(this);
            if (m_awake || m_destroyed) return;

            m_awake = true;
            for (size_t index = 0; index < m_components.size(); ++index)
                m_components[index]->NotifyAwake();
        }

        void GameObject::Start()
        {
            CallbackScope scope(this);
            if (m_destroyed) return;
            if (!m_awake) Awake();
            if (m_started || m_destroyed) return;

            m_started = true;
            for (size_t index = 0; index < m_components.size(); ++index)
                m_components[index]->NotifyStart();
        }

        void GameObject::Update(float deltaTime)
        {
            CallbackScope scope(this);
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
            CallbackScope scope(this);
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
            CallbackScope scope(this);
            if (m_isActive == active || m_destroyed) return;

            m_isActive = active;

            // Activation callbacks can add components and reallocate the vector.
            for (size_t index = 0; index < m_components.size(); ++index)
                m_components[index]->RefreshActivation();
        }

        void GameObject::SetScene(Scene* scene)
        {
            m_scene = scene;
        }

        void GameObject::Destroy()
        {
            CallbackScope scope(this);
            if (m_destroyed) return;

            m_destroyed = true;
            m_isActive = false;

            for (size_t i = 0; i < m_components.size(); ++i)
            {
                if (m_components[i] && !m_components[i]->IsDestroyed())
                {
                    m_components[i]->NotifyDestroy();
                    NotifyComponentRemoved(m_components[i].get());
                }
            }
        }

        void GameObject::NotifyComponentRemoved(Components::Component* component)
        {
            if (m_scene)
                m_scene->NotifyComponentRemoved(component);
        }

        void GameObject::CleanupDestroyedComponents()
        {
            // Move removed components out before invoking their destructors.
            // Destructors may modify other objects/components in the scene.
            std::vector<std::unique_ptr<Components::Component>> removed;
            for (size_t index = 0; index < m_components.size(); ++index)
            {
                if (m_components[index] && m_components[index]->IsDestroyed())
                    removed.push_back(std::move(m_components[index]));
            }
            std::erase_if(m_components, [](const auto& component) { return !component; });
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
