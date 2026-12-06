#pragma once

#include <type_traits>
#include <utility>

#include "gameobject.h"
#include "singularity/components/component.h"
#include "singularity/components/transform.h"

namespace Singularity
{
    namespace Scene
    {
        template<typename T, typename... Args>
        T* GameObject::AddComponent(Args&&... args)
        {
            CallbackScope scope(this);
            static_assert(std::is_base_of_v<Components::Component, T>, "T must derive from Component");

            if (m_destroyed)
                return nullptr;

            if constexpr (std::is_same_v<T, Components::Transform>)
            {
                if (m_transform)
                {
                    return m_transform;
                }
            }

            auto component = std::make_unique<T>(std::forward<Args>(args)...);
            component->SetGameObject(this);

            T* raw = component.get();

            if constexpr (std::is_same_v<T, Components::Transform>)
            {
                m_transform = raw;
            }

            m_components.push_back(std::move(component));

            if (m_awake)
                raw->NotifyAwake();
            if (m_started)
                raw->NotifyStart();

            return raw;
        }

        template<typename T>
        bool GameObject::RemoveComponent()
        {
            CallbackScope scope(this);
            static_assert(std::is_base_of_v<Components::Component, T>, "T must derive from Component");

            if constexpr (std::is_same_v<T, Components::Transform>)
                return false;

            for (size_t index = 0; index < m_components.size(); ++index)
            {
                T* component = dynamic_cast<T*>(m_components[index].get());
                if (!component || component->IsDestroyed()) continue;

                component->Destroy();
                return true;
            }
            return false;
        }

        template<typename T>
        T* GameObject::GetComponent() const
        {
            static_assert(std::is_base_of_v<Components::Component, T>, "T must derive from Component");

            for (const auto& component : m_components)
            {
                T* found = dynamic_cast<T*>(component.get());
                if (found && !found->IsDestroyed())
                {
                    return found;
                }
            }
            return nullptr;
        }
    }
}
