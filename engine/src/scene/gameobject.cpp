#include "singularity/scene/gameobject.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include "singularity/components/component.h"
#include "singularity/components/transform.h"
#include "singularity/reflection/type_info.h"
#include "singularity/scene/scene.h"
#include "singularity/utils/logger.h"

namespace Singularity
{
    namespace Scene
    {
        namespace
        {
            struct LocalTransform
            {
                glm::vec3 position;
                glm::quat rotation;
                glm::vec3 scale;
            };

            Result<LocalTransform> DecomposeLocalTransform(const glm::mat4& matrix)
            {
                for (int column = 0; column < 4; ++column)
                {
                    for (int row = 0; row < 4; ++row)
                    {
                        if (!std::isfinite(matrix[column][row]))
                            return Error(ErrorCode::InvalidArgument, "World transform is not finite");
                    }
                }

                glm::vec3 scale(glm::length(glm::vec3(matrix[0])),
                    glm::length(glm::vec3(matrix[1])), glm::length(glm::vec3(matrix[2])));
                if (scale.x < 1e-6f || scale.y < 1e-6f || scale.z < 1e-6f)
                    return Error(ErrorCode::InvalidArgument, "Cannot preserve a singular world transform");

                glm::mat3 basis{ glm::vec3(matrix[0]) / scale.x,
                    glm::vec3(matrix[1]) / scale.y, glm::vec3(matrix[2]) / scale.z };
                if (glm::determinant(basis) < 0.0f)
                {
                    scale.x = -scale.x;
                    basis[0] = -basis[0];
                }
                const glm::quat rotation = glm::normalize(glm::quat_cast(basis));
                const glm::vec3 position(matrix[3]);
                const glm::mat4 reconstructed = glm::translate(glm::mat4(1.0f), position) *
                    glm::mat4_cast(rotation) * glm::scale(glm::mat4(1.0f), scale);
                for (int column = 0; column < 4; ++column)
                {
                    for (int row = 0; row < 4; ++row)
                    {
                        if (std::abs(reconstructed[column][row] - matrix[column][row]) >
                            1e-4f * std::max(1.0f, std::abs(matrix[column][row])))
                            return Error(ErrorCode::InvalidArgument, "Reparenting would require a sheared transform");
                    }
                }
                return LocalTransform{ position, rotation, scale };
            }
        }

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
            , m_id(GenerateObjectId())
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
            if (!IsActive()) return;

            for (size_t index = 0; index < m_components.size(); ++index)
            {
                Components::Component* component = m_components[index].get();
                if (component && component->IsActive())
                    component->Update(deltaTime);
            }
        }

        void GameObject::FixedUpdate(float fixedDeltaTime)
        {
            CallbackScope scope(this);
            if (!IsActive()) return;

            for (size_t index = 0; index < m_components.size(); ++index)
            {
                Components::Component* component = m_components[index].get();
                if (component && component->IsActive())
                    component->FixedUpdate(fixedDeltaTime);
            }
        }

        Components::Component* GameObject::AddComponent(std::unique_ptr<Components::Component> component)
        {
            CallbackScope scope(this);
            if (m_destroyed || !component)
                return nullptr;

            if (auto* transform = dynamic_cast<Components::Transform*>(component.get()))
            {
                if (m_transform)
                    return m_transform;

                m_transform = transform;
            }

            Components::Component* raw = component.get();
            raw->SetGameObject(this);

            m_components.push_back(std::move(component));

            if (m_awake)
                raw->NotifyAwake();
            if (m_started)
                raw->NotifyStart();

            return raw;
        }

        Components::Component* GameObject::CreateComponent(Reflection::TypeId typeId)
        {
            CallbackScope scope(this);
            if (m_destroyed)
                return nullptr;

            const Reflection::TypeInfo* info = Reflection::TypeRegistry::Get().Find(typeId);
            if (!info || !info->create)
            {
                Utils::Logger::LogError("Reflection",
                    "Cannot create component, unknown or non-creatable type id " + std::to_string(typeId),
                    Utils::LoggerErrorType::NonCritical);
                return nullptr;
            }

            if (typeId == Components::Transform::kTypeId && m_transform)
                return m_transform;

            return AddComponent(info->create());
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
            RefreshSubtreeActivation();
        }

        Result<void> GameObject::SetParent(GameObject* parent, bool keepWorldTransform)
        {
            CallbackScope scope(this);
            if (m_destroyed || (parent && parent->IsDestroyed()))
                return Error(ErrorCode::InvalidArgument, "Cannot reparent destroyed objects");
            if (parent == this || (parent && parent->IsDescendantOf(*this)))
                return Error(ErrorCode::InvalidArgument, "GameObject hierarchy cannot contain cycles");
            if (parent && parent->GetScene() != m_scene)
                return Error(ErrorCode::InvalidArgument, "Parent and child must belong to the same scene");
            if (parent == m_parent)
                return {};

            std::optional<LocalTransform> local;
            if (keepWorldTransform)
            {
                glm::mat4 matrix = m_transform->GetWorldMatrix();
                if (parent)
                {
                    const glm::mat4 parentWorld = parent->GetTransform()->GetWorldMatrix();
                    const float determinant = glm::determinant(parentWorld);
                    if (!std::isfinite(determinant) || std::abs(determinant) < 1e-12f)
                        return Error(ErrorCode::InvalidArgument, "Parent world transform is singular");
                    matrix = glm::inverse(parentWorld) * matrix;
                }
                const auto decomposition = DecomposeLocalTransform(matrix);
                if (!decomposition)
                    return decomposition.GetError();
                local = decomposition.Value();
            }

            if (parent)
                parent->m_children.push_back(this);
            if (m_parent)
                std::erase(m_parent->m_children, this);
            m_parent = parent;
            if (local)
            {
                m_transform->SetLocalPosition(local->position);
                m_transform->SetLocalRotation(local->rotation);
                m_transform->SetLocalScale(local->scale);
            }
            m_transform->SetDirty();
            RefreshSubtreeActivation();
            return {};
        }

        GameObject* GameObject::GetParent() const
        {
            return m_parent;
        }

        const std::vector<GameObject*>& GameObject::GetChildren() const
        {
            return m_children;
        }

        GameObject* GameObject::GetChild(uint32_t index) const
        {
            return index < m_children.size() ? m_children[index] : nullptr;
        }

        bool GameObject::IsDescendantOf(const GameObject& object) const
        {
            for (const GameObject* parent = m_parent; parent; parent = parent->m_parent)
            {
                if (parent == &object)
                    return true;
            }
            return false;
        }

        std::vector<GameObject*> GameObject::CollectSubtree()
        {
            std::vector<GameObject*> objects;
            std::vector<GameObject*> pending{ this };
            while (!pending.empty())
            {
                GameObject* object = pending.back();
                pending.pop_back();
                objects.push_back(object);
                for (auto child = object->m_children.rbegin(); child != object->m_children.rend(); ++child)
                    pending.push_back(*child);
            }
            return objects;
        }

        void GameObject::RefreshSubtreeActivation()
        {
            for (GameObject* object : CollectSubtree())
            {
                for (size_t index = 0; index < object->m_components.size(); ++index)
                    object->m_components[index]->RefreshActivation();
            }
        }

        void GameObject::SetScene(Scene* scene)
        {
            m_scene = scene;
        }

        void GameObject::SetId(ObjectId id)
        {
            if (id != kInvalidObjectId)
                m_id = id;
        }

        void GameObject::Destroy()
        {
            CallbackScope scope(this);
            if (m_destroyed) return;

            const auto objects = CollectSubtree();
            for (GameObject* object : objects)
            {
                object->m_destroyed = true;
                object->m_isActive = false;
            }

            for (auto it = objects.rbegin(); it != objects.rend(); ++it)
            {
                GameObject* object = *it;
                for (size_t i = 0; i < object->m_components.size(); ++i)
                {
                    if (object->m_components[i] && !object->m_components[i]->IsDestroyed())
                    {
                        object->m_components[i]->NotifyDestroy();
                        object->NotifyComponentRemoved(object->m_components[i].get());
                    }
                }
            }
            for (GameObject* object : objects)
            {
                if (object->m_parent)
                    std::erase(object->m_parent->m_children, object);
                object->m_parent = nullptr;
                object->m_children.clear();
            }
        }

        void GameObject::NotifyComponentRemoved(Components::Component* component)
        {
            if (m_scene)
                m_scene->NotifyComponentRemoved(component);
        }

        void GameObject::CleanupDestroyedComponents()
        {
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
            return IsActiveSelf() && (!m_parent || m_parent->IsActive());
        }

        bool GameObject::IsActiveSelf() const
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

        ObjectId GameObject::GetId() const
        {
            return m_id;
        }

        const std::string& GameObject::GetName() const
        {
            return m_name;
        }

        const std::vector<std::unique_ptr<Components::Component>>& GameObject::GetComponents() const
        {
            return m_components;
        }
    }
}