#include "singularity/components/camera.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include <singularity/components/transform.h>
#include <singularity/scene/gameobject.h>

namespace Singularity
{
    namespace Components
    {
        namespace
        {
            constexpr float kMinFov = 1.0f;
            constexpr float kMaxFov = 179.0f;
            constexpr float kMinNearPlane = 1e-4f;
            constexpr float kMaxPitch = 89.0f;

            glm::vec3 DirectionFromAngles(float yaw, float pitch)
            {
                const float yawRadians = glm::radians(yaw);
                const float pitchRadians = glm::radians(pitch);
                const float cosPitch = glm::cos(pitchRadians);

                return glm::vec3(
                    -glm::sin(yawRadians) * cosPitch,
                    glm::sin(pitchRadians),
                    -glm::cos(yawRadians) * cosPitch);
            }
        }

        Camera::Camera() = default;

        Camera::~Camera() = default;

        Transform* Camera::GetTransform() const
        {
            if (!m_gameObject) return nullptr;
            return m_gameObject->GetTransform();
        }

        glm::vec3 Camera::GetPosition() const
        {
            const Transform* transform = GetTransform();
            if (!transform) return glm::vec3(0.0f);

            return transform->GetWorldPosition();
        }

        glm::vec3 Camera::GetForward() const
        {
            const Transform* transform = GetTransform();
            if (!transform) return glm::vec3(0.0f, 0.0f, -1.0f);

            return transform->GetForward();
        }

        void Camera::SetFov(float fov)
        {
            m_fov = glm::clamp(fov, kMinFov, kMaxFov);
        }

        float Camera::GetFov() const
        {
            return m_fov;
        }

        void Camera::SetNearPlane(float nearPlane)
        {
            m_near = std::max(nearPlane, kMinNearPlane);
            m_far = std::max(m_far, m_near + 1e-3f);
        }

        float Camera::GetNearPlane() const
        {
            return m_near;
        }

        void Camera::SetFarPlane(float farPlane)
        {
            m_far = std::max(farPlane, m_near + 1e-3f);
        }

        float Camera::GetFarPlane() const
        {
            return m_far;
        }

        void Camera::SetYaw(float yaw)
        {
            ApplyDirection(DirectionFromAngles(yaw, GetPitch()));
        }

        float Camera::GetYaw() const
        {
            const glm::vec3 forward = GetForward();
            return glm::degrees(std::atan2(-forward.x, -forward.z));
        }

        void Camera::SetPitch(float pitch)
        {
            ApplyDirection(DirectionFromAngles(GetYaw(), glm::clamp(pitch, -kMaxPitch, kMaxPitch)));
        }

        float Camera::GetPitch() const
        {
            const glm::vec3 forward = GetForward();
            return glm::degrees(glm::asin(glm::clamp(forward.y, -1.0f, 1.0f)));
        }

        void Camera::SetLookAt(const glm::vec3& target)
        {
            Transform* transform = GetTransform();
            if (!transform) return;

            transform->LookAt(target);
        }

        void Camera::ApplyDirection(const glm::vec3& direction)
        {
            const float lengthSquared = glm::dot(direction, direction);
            if (lengthSquared < 1e-12f) return;

            Transform* transform = GetTransform();
            if (!transform) return;

            const glm::vec3 normalized = direction * glm::inversesqrt(lengthSquared);
            transform->LookAt(transform->GetWorldPosition() + normalized);
        }

        glm::mat4 Camera::GetViewMatrix() const
        {
            const glm::vec3 position = GetPosition();
            const glm::vec3 forward = GetForward();

            const Transform* transform = GetTransform();
            glm::vec3 up = transform ? transform->GetUp() : glm::vec3(0.0f, 1.0f, 0.0f);
            if (std::abs(glm::dot(forward, up)) > 0.999f)
                up = glm::vec3(0.0f, 0.0f, 1.0f);

            return glm::lookAt(position, position + forward, up);
        }

        glm::mat4 Camera::GetProjectionMatrix(float aspect) const
        {
            const float safeFov = glm::clamp(m_fov, kMinFov, kMaxFov);
            const float safeAspect = (aspect > 0.0f && std::isfinite(aspect)) ? aspect : 1.0f;
            const float safeNear = std::max(m_near, kMinNearPlane);
            const float safeFar = std::max(m_far, safeNear + 1e-3f);

            return glm::perspective(glm::radians(safeFov), safeAspect, safeNear, safeFar);
        }

        void Camera::Serialize(Serialization::Json& json) const
        {
            json["fov"] = m_fov;
            json["near"] = m_near;
            json["far"] = m_far;
        }

        void Camera::Deserialize(const Serialization::Json& json)
        {
            if (const auto fov = json.find("fov"); fov != json.end() && fov->is_number())
                SetFov(fov->get<float>());

            if (const auto nearPlane = json.find("near"); nearPlane != json.end() && nearPlane->is_number())
                SetNearPlane(nearPlane->get<float>());

            if (const auto farPlane = json.find("far"); farPlane != json.end() && farPlane->is_number())
                SetFarPlane(farPlane->get<float>());
        }

        SINGULARITY_REGISTER_COMPONENT(Camera, Component, Reflection::TypeFlags::None)
        {
            using namespace Reflection;

            SINGULARITY_PROPERTY(Camera, m_fov, "fov", Float,
                DisplayName("Field of View"), Range(kMinFov, kMaxFov, 0.5),
                Tooltip("Vertical field of view in degrees"));
            SINGULARITY_PROPERTY(Camera, m_near, "near", Float,
                DisplayName("Near Plane"), Range(kMinNearPlane, 10.0),
                Tooltip("Distance to the near clipping plane"));
            SINGULARITY_PROPERTY(Camera, m_far, "far", Float,
                DisplayName("Far Plane"), Range(kMinNearPlane, 100000.0),
                Tooltip("Distance to the far clipping plane"));
        }
    }
}