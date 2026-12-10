#include "singularity/components/transform.h"

#include <cmath>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/quaternion.hpp>

#include <singularity/serialization/value.h>
#include <singularity/scene/gameobject.h>

namespace Singularity
{
    namespace Components
    {
        namespace
        {
            glm::vec3 SafeNormalize(const glm::vec3& value, const glm::vec3& fallback)
            {
                const float lengthSquared = glm::dot(value, value);
                if (lengthSquared < 1e-12f)
                    return fallback;

                return value * glm::inversesqrt(lengthSquared);
            }
        }

        Transform::Transform()
            : m_localPosition(0.0f)
            , m_localRotation(1.0f, 0.0f, 0.0f, 0.0f)
            , m_localScale(1.0f)
            , m_worldMatrix(1.0f)
            , m_isDirty(true)
        {
        }

        Transform::~Transform() = default;

        void Transform::SetLocalPosition(const glm::vec3& position)
        {
            if (m_localPosition == position) return;

            m_localPosition = position;
            SetDirty();
        }

        void Transform::SetLocalRotation(const glm::quat& rotation)
        {
            const float lengthSquared = glm::dot(rotation, rotation);
            if (lengthSquared < 1e-12f) return;

            const glm::quat normalized = glm::normalize(rotation);
            if (m_localRotation == normalized) return;

            m_localRotation = normalized;
            SetDirty();
        }

        void Transform::SetLocalRotationEuler(const glm::vec3& eulerAngles)
        {
            SetLocalRotation(glm::quat(glm::radians(eulerAngles)));
        }

        void Transform::SetWorldPosition(const glm::vec3& position)
        {
            if (const Transform* parent = GetParent())
            {
                const glm::vec3 localPosition =
                    glm::vec3(glm::inverse(parent->GetWorldMatrix()) * glm::vec4(position, 1.0f));
                SetLocalPosition(localPosition);
                return;
            }

            SetLocalPosition(position);
        }

        void Transform::SetLocalScale(const glm::vec3& scale)
        {
            if (m_localScale == scale) return;

            m_localScale = scale;
            SetDirty();
        }

        void Transform::SetWorldRotation(const glm::quat& rotation)
        {
            const Transform* parent = GetParent();
            SetLocalRotation(parent ? glm::inverse(parent->GetWorldRotation()) * rotation : rotation);
        }

        void Transform::Translate(const glm::vec3& delta)
        {
            SetLocalPosition(m_localPosition + delta);
        }

        void Transform::Rotate(const glm::quat& deltaRotation)
        {
            SetLocalRotation(m_localRotation * deltaRotation);
        }

        void Transform::RotateEuler(const glm::vec3& eulerAngles)
        {
            Rotate(glm::quat(glm::radians(eulerAngles)));
        }

        void Transform::LookAt(const glm::vec3& target, const glm::vec3& up)
        {
            const glm::vec3 position = GetWorldPosition();
            const glm::vec3 direction = target - position;
            if (glm::dot(direction, direction) < 1e-12f) return;

            glm::vec3 safeUp = SafeNormalize(up, glm::vec3(0.0f, 1.0f, 0.0f));
            const glm::vec3 forward = glm::normalize(direction);
            if (std::abs(glm::dot(forward, safeUp)) > 0.999f)
            {
                safeUp = std::abs(forward.z) < 0.999f
                    ? glm::vec3(0.0f, 0.0f, 1.0f)
                    : glm::vec3(1.0f, 0.0f, 0.0f);
            }

            const glm::mat4 look = glm::inverse(glm::lookAt(position, target, safeUp));

            SetWorldRotation(glm::quat_cast(look));
        }

        const glm::vec3& Transform::GetLocalPosition() const
        {
            return m_localPosition;
        }

        const glm::quat& Transform::GetLocalRotation() const
        {
            return m_localRotation;
        }

        const glm::vec3& Transform::GetLocalScale() const
        {
            return m_localScale;
        }

        glm::vec3 Transform::GetWorldPosition() const
        {
            UpdateMatrices();
            return glm::vec3(m_worldMatrix[3]);
        }

        glm::quat Transform::GetWorldRotation() const
        {
            const Transform* parent = GetParent();
            return parent ? glm::normalize(parent->GetWorldRotation() * m_localRotation) : m_localRotation;
        }

        const glm::mat4& Transform::GetWorldMatrix() const
        {
            UpdateMatrices();
            return m_worldMatrix;
        }

        Transform* Transform::GetParent() const
        {
            const Scene::GameObject* parent = m_gameObject ? m_gameObject->GetParent() : nullptr;
            return parent ? parent->GetTransform() : nullptr;
        }

        std::vector<Transform*> Transform::GetChildren() const
        {
            std::vector<Transform*> children;
            if (m_gameObject)
            {
                children.reserve(m_gameObject->GetChildren().size());
                for (const Scene::GameObject* child : m_gameObject->GetChildren())
                    children.push_back(child->GetTransform());
            }
            return children;
        }

        const Transform* Transform::GetChild(uint32_t index) const
        {
            const Scene::GameObject* child = m_gameObject ? m_gameObject->GetChild(index) : nullptr;
            return child ? child->GetTransform() : nullptr;
        }

        glm::vec3 Transform::GetForward() const
        {
            return GetWorldRotation() * glm::vec3(0.0f, 0.0f, -1.0f);
        }

        glm::vec3 Transform::GetUp() const
        {
            return GetWorldRotation() * glm::vec3(0.0f, 1.0f, 0.0f);
        }

        glm::vec3 Transform::GetRight() const
        {
            return GetWorldRotation() * glm::vec3(1.0f, 0.0f, 0.0f);
        }

        glm::vec3 Transform::TransformPoint(const glm::vec3& point) const
        {
            UpdateMatrices();
            return glm::vec3(m_worldMatrix * glm::vec4(point, 1.0f));
        }

        glm::vec3 Transform::InverseTransformPoint(const glm::vec3& point) const
        {
            UpdateMatrices();
            return glm::vec3(glm::inverse(m_worldMatrix) * glm::vec4(point, 1.0f));
        }

        void Transform::Serialize(Serialization::Json& json) const
        {
            json["position"] = Serialization::EncodeVec3(m_localPosition);
            json["rotation"] = Serialization::EncodeQuat(m_localRotation);
            json["scale"] = Serialization::EncodeVec3(m_localScale);
        }

        void Transform::Deserialize(const Serialization::Json& json)
        {
            if (const auto position = json.find("position"); position != json.end())
            {
                if (const auto value = Serialization::DecodeVec3(*position))
                    SetLocalPosition(*value);
            }

            if (const auto rotation = json.find("rotation"); rotation != json.end())
            {
                if (const auto value = Serialization::DecodeQuat(*rotation))
                    SetLocalRotation(*value);
            }

            if (const auto scale = json.find("scale"); scale != json.end())
            {
                if (const auto value = Serialization::DecodeVec3(*scale))
                    SetLocalScale(*value);
            }
        }

        void Transform::SetDirty()
        {
            m_isDirty = true;
        }

        void Transform::UpdateMatrices() const
        {
            const Transform* parent = GetParent();
            const glm::mat4* parentWorld = parent ? &parent->GetWorldMatrix() : nullptr;
            const uint64_t parentRevision = parent ? parent->m_worldRevision : 0;
            if (!m_isDirty && m_parentRevision == parentRevision) return;

            const glm::mat4 localMatrix = glm::translate(glm::mat4(1.0f), m_localPosition)
                                        * glm::mat4_cast(m_localRotation)
                                        * glm::scale(glm::mat4(1.0f), m_localScale);

            m_worldMatrix = parentWorld ? *parentWorld * localMatrix : localMatrix;
            m_parentRevision = parentRevision;
            ++m_worldRevision;
            m_isDirty = false;
        }

        SINGULARITY_REGISTER_COMPONENT(Transform, Component, Reflection::TypeFlags::Singleton)
        {
            using namespace Reflection;

            SINGULARITY_PROPERTY(Transform, m_localPosition, "localPosition", Vec3,
                DisplayName("Local Position"),
                Tooltip("Position relative to the parent transform"));
            SINGULARITY_PROPERTY(Transform, m_localRotation, "localRotation", Quat,
                DisplayName("Local Rotation"),
                Tooltip("Orientation relative to the parent transform"));
            SINGULARITY_PROPERTY(Transform, m_localScale, "localScale", Vec3,
                DisplayName("Local Scale"),
                Tooltip("Scale factors relative to the parent transform"));
        }
    }
}