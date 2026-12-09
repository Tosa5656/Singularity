#pragma once

#include <singularitylib_export.h>

#include <singularity/reflection/type_id.h>
#include <singularity/serialization/json.h>

namespace Singularity
{
    namespace Scene
    {
        class GameObject;
    }

    namespace Reflection
    {
        struct TypeInfo;
    }

    namespace Components
    {
        class SINGULARITY_EXPORT Component
        {
        public:
            Component();
            virtual ~Component();

            static constexpr const char* kTypeName = "Singularity.Components.Component";
            static constexpr Reflection::TypeId kTypeId = Reflection::HashTypeName(kTypeName);
            static void RegisterProperties(Reflection::TypeInfo& info);

            [[nodiscard]] virtual Reflection::TypeId GetTypeId() const { return kTypeId; }
            [[nodiscard]] virtual const char* GetTypeName() const { return kTypeName; }
            [[nodiscard]] static bool IsAlive(const Component* component);

            void Destroy();

            virtual void Awake() {}
            virtual void Start() {}
            virtual void Update(float) {}
            virtual void FixedUpdate(float) {}
            virtual void OnEnable() {}
            virtual void OnDisable() {}
            virtual void OnDestroy() {}

            virtual void Serialize(Serialization::Json&) const {}
            virtual void Deserialize(const Serialization::Json&) {}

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