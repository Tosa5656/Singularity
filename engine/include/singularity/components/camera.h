#pragma once

#include <glm/glm.hpp>

#include <singularitylib_export.h>

#include <singularity/reflection/registration.h>

#include "component.h"

namespace Singularity
{
    namespace Components
    {
        class Transform;

        class SINGULARITY_EXPORT Camera : public Component
        {
        public:
            Camera();
            ~Camera() override;

            glm::vec3 GetPosition() const;
            glm::vec3 GetForward() const;

            void SetFov(float fov);
            float GetFov() const;
            void SetNearPlane(float nearPlane);
            float GetNearPlane() const;
            void SetFarPlane(float farPlane);
            float GetFarPlane() const;

            void SetYaw(float yaw);
            float GetYaw() const;
            void SetPitch(float pitch);
            float GetPitch() const;

            void SetLookAt(const glm::vec3& target);

            glm::mat4 GetViewMatrix() const;
            glm::mat4 GetProjectionMatrix(float aspect) const;

            void Serialize(Serialization::Json& json) const override;
            void Deserialize(const Serialization::Json& json) override;

            SINGULARITY_DECLARE_COMPONENT(Camera, "Singularity.Components.Camera")
        private:
            Transform* GetTransform() const;
            void ApplyDirection(const glm::vec3& direction);

            float m_fov = 45.0f;
            float m_near = 0.1f;
            float m_far = 1000.0f;
        };
    }
}