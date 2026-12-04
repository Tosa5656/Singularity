#pragma once

#include <singularity/scene/gameobject.h>

#include "component.h"

namespace Singularity
{
    namespace Components
    {
        template<typename T>
        T* Component::GetComponent() const
        {
            if (!m_gameObject) return nullptr;
            return m_gameObject->template GetComponent<T>();
        }
    }
}