#pragma once

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <singularitylib_export.h>

#include <singularity/reflection/registration.h>

#include "component.h"

namespace Singularity
{
    namespace Components
    {
        class SINGULARITY_EXPORT Transform : public Component
        {
        public:
            Transform();
            ~Transform() override;

            void SetLocalPosition(const glm::vec3& position);
            void SetWorldPosition(const glm::vec3& position);
            void SetLocalRotation(const glm::quat& rotation);
            void SetLocalRotationEuler(const glm::vec3& eulerAngles);
            void SetLocalScale(const glm::vec3& scale);
            void SetWorldRotation(const glm::quat& rotation);

            void Translate(const glm::vec3& delta);
            void Rotate(const glm::quat& deltaRotation);
            void RotateEuler(const glm::vec3& eulerAngles);
            void LookAt(const glm::vec3& target, const glm::vec3& up = glm::vec3(0.0f, 1.0f, 0.0f));

            void Serialize(Serialization::Json& json) const override;
            void Deserialize(const Serialization::Json& json) override;

            const glm::vec3& GetLocalPosition() const;
            const glm::quat& GetLocalRotation() const;
            const glm::vec3& GetLocalScale() const;
            glm::vec3 GetWorldPosition() const;
            glm::quat GetWorldRotation() const;
            const glm::mat4& GetWorldMatrix() const;
            Transform* GetParent() const;
            std::vector<Transform*> GetChildren() const;
            const Transform* GetChild(uint32_t index) const;
            glm::vec3 GetForward() const;
            glm::vec3 GetUp() const;
            glm::vec3 GetRight() const;

            glm::vec3 TransformPoint(const glm::vec3& point) const;
            glm::vec3 InverseTransformPoint(const glm::vec3& point) const;

            SINGULARITY_DECLARE_COMPONENT(Transform, "Singularity.Components.Transform")
        private:
            friend class Scene::GameObject;
            void SetDirty();
            void UpdateMatrices() const;

            glm::vec3 m_localPosition;
            glm::quat m_localRotation;
            glm::vec3 m_localScale;

            mutable glm::mat4 m_worldMatrix;

            mutable bool m_isDirty;
            mutable uint64_t m_worldRevision = 0;
            mutable uint64_t m_parentRevision = 0;
        };
    }
}